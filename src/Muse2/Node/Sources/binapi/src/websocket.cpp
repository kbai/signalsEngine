
// ----------------------------------------------------------------------------
//                              Apache License
//                        Version 2.0, January 2004
//                     http://www.apache.org/licenses/
//
// This file is part of binapi(https://github.com/niXman/binapi) project.
//
// Copyright (c) 2019-2021 niXman (github dot nixman dog pm.me). All rights reserved.
// ----------------------------------------------------------------------------

#include <binapi/websocket.hpp>
#include <binapi/types.hpp>
#include <binapi/message.hpp>
#include <binapi/fnv1a.hpp>
#include <binapi/flatjson.hpp>
#include <binapi/errors.hpp>

#include <boost/asio/io_context.hpp>
#include <boost/asio/connect.hpp>
#include <boost/asio/ip/tcp.hpp>
#include <boost/asio/post.hpp>
#include <boost/asio/steady_timer.hpp>
#include <boost/asio/strand.hpp>
#include <boost/asio/ssl/stream.hpp>

#include <boost/beast/core.hpp>
#include <boost/beast/websocket.hpp>
#include <boost/beast/websocket/ssl.hpp>

#include <boost/callable_traits.hpp>
#include <boost/algorithm/string/case_conv.hpp>

#include <boost/intrusive/set.hpp>

#include <map>
#include <set>
#include <cstring>
#include <chrono>
#include <memory>

#include <iostream> // TODO: comment out

#define __BINAPI_CB_ON_ERROR(cb, ec) \
    cb(__FILE__ "(" BOOST_PP_STRINGIZE(__LINE__) ")", ec.value(), ec.message(), nullptr, 0);

namespace binapi
{
    namespace ws
    {

        struct websockets;

        /*************************************************************************************************/

        struct websocket : std::enable_shared_from_this<websocket>
        {
            friend struct websockets;

            explicit websocket(boost::asio::io_context &ioctx, const std::vector<uint32_t>& subList = {})
                                : m_ioctx{ioctx},
                                    m_strand{boost::asio::make_strand(m_ioctx)},
                                    m_ssl{boost::asio::ssl::context::sslv23_client},
                                    m_resolver{m_ioctx},
                                    m_ws{new ws_stream_t{m_ioctx, m_ssl}},
                                    m_buf{},
                                    m_host{},
                                    m_port{},
                                    m_target{},
                                    m_stop_requested{},
                                    m_deferred_timer{m_strand},
                                    m_heartbeat_timer{m_strand},
                                    m_subList(subList)
            {
            }
            virtual ~websocket()
            {
            }

            using on_message_received_cb = std::function<
                bool(const char *fl, int ec, std::string errmsg, const char *ptr, std::size_t size)>; // when 'false' returned the stop will called

            using holder_type = std::shared_ptr<websocket>;
            void start(const std::string &host, const std::string &port, const std::string &target, on_message_received_cb cb, holder_type holder)
            {
                m_stop_requested = false;
                m_first = true;
                m_running.store(true);
                return async_start(host, port, target, std::move(cb), std::move(holder));
            }

            void stop()
            {
                m_stop_requested = true;
                m_running.store(false);
                cancel_timers();

                if (m_ws && m_ws->next_layer().next_layer().is_open())
                {
                    boost::system::error_code ec;
                    m_ws->close(boost::beast::websocket::close_code::normal, ec);
                }
            }

            void async_stop()
            {
                m_stop_requested = true;
                holder_type holder = shared_from_this();

                if (m_ws && m_ws->next_layer().next_layer().is_open())
                {
                    m_ws->async_close(
                        boost::beast::websocket::close_code::normal,
                        boost::asio::bind_executor(m_strand, [holder = std::move(holder)](const boost::system::error_code &) {}));
                }
            }

        private:
            using ws_stream_t = boost::beast::websocket::stream<boost::asio::ssl::stream<boost::asio::ip::tcp::socket>>;

            void cancel_timers()
            {
                boost::system::error_code ec;
                m_deferred_timer.cancel(ec);
                m_heartbeat_timer.cancel(ec);
            }

            void send_heartbeat(holder_type holder)
            {
                if (m_stop_requested || !m_running.load(std::memory_order_relaxed))
                {
                    return;
                }

                if (!m_ws || !m_ws->next_layer().next_layer().is_open())
                {
                    return;
                }

                auto msg = std::make_shared<std::string>(
                    "[\"{\\\"_event\\\":\\\"heartbeat\\\",\\\"data\\\":\\\"h\\\"}\"]");
                m_ws->async_write(
                    boost::asio::buffer(*msg),
                    boost::asio::bind_executor(
                        m_strand,
                        [this, holder = std::move(holder), msg](boost::system::error_code ec, std::size_t /*wr*/) mutable
                        {
                            if (ec || m_stop_requested || !m_running.load(std::memory_order_relaxed))
                            {
                                return;
                            }
                            schedule_next_heartbeat(std::move(holder));
                        }));
            }

            void schedule_next_heartbeat(holder_type holder)
            {
                if (m_stop_requested || !m_running.load(std::memory_order_relaxed))
                {
                    return;
                }

                m_heartbeat_timer.expires_after(std::chrono::seconds(3));
                m_heartbeat_timer.async_wait(
                    boost::asio::bind_executor(
                        m_strand,
                        [this, holder = std::move(holder)](boost::system::error_code ec) mutable
                        {
                            if (ec || m_stop_requested || !m_running.load(std::memory_order_relaxed))
                            {
                                return;
                            }
                            send_heartbeat(std::move(holder));
                        }));
            }

            void close_socket()
            {
                m_running.store(false);
                cancel_timers();

                boost::system::error_code ec;
                if (m_ws && m_ws->next_layer().next_layer().is_open())
                {
                    m_ws->close(boost::beast::websocket::close_code::normal, ec);
                    m_ws->next_layer().next_layer().close(ec);
                }

                m_buf.consume(m_buf.size());
            }

            void schedule_reconnect(on_message_received_cb cb, holder_type holder)
            {
                if (m_stop_requested)
                {
                    close_socket();
                    return;
                }

                if (m_reconnecting.exchange(true, std::memory_order_acq_rel))
                {
                    return;
                }

                const auto attempt = ++m_reconnect_count;
                m_reconnect_inflight.store(true, std::memory_order_release);

                std::cout << "websocket(" << this << "): reconnect scheduled, attempt=" << attempt
                          << ", host=" << m_host << ", port=" << m_port << ", target=" << m_target << std::endl;

                boost::asio::post(
                    m_strand,
                    [this, cb = std::move(cb), holder = std::move(holder), attempt]() mutable
                    {
                        if (m_stop_requested)
                        {
                            m_reconnecting.store(false, std::memory_order_release);
                            close_socket();
                            return;
                        }

                        close_socket();
                        m_first = true;

                        // Recreate the websocket stream to ensure a clean reconnect.
                        m_ws.reset(new ws_stream_t{m_ioctx, m_ssl});

                        std::cout << "websocket(" << this << "): reconnecting now, attempt=" << attempt << std::endl;

                        m_running.store(true);
                        async_start(m_host, m_port, m_target, std::move(cb), std::move(holder));
                    });
            }

            void async_start(const std::string &host, const std::string &port, const std::string &target, on_message_received_cb cb, holder_type holder)
            {
                m_host = host;
                m_port = port;
                m_target = target;

                m_resolver.async_resolve(
                    m_host,
                    port,
                    boost::asio::bind_executor(
                        m_strand,
                        [this, cb = std::move(cb), holder = std::move(holder)](boost::system::error_code ec, boost::asio::ip::tcp::resolver::results_type res) mutable
                        {
                if ( ec ) {
                    if ( !m_stop_requested ) { __BINAPI_CB_ON_ERROR(cb, ec); }
                    schedule_reconnect(std::move(cb), std::move(holder));
                } else {
                    async_connect(std::move(res), std::move(cb), std::move(holder));
                }
                        }));
            }
            void async_connect(boost::asio::ip::tcp::resolver::results_type res, on_message_received_cb cb, holder_type holder)
            {
                if (!SSL_set_tlsext_host_name(m_ws->next_layer().native_handle(), m_host.c_str()))
                {
                    auto error_code = boost::beast::error_code(
                        static_cast<int>(::ERR_get_error()), boost::asio::error::get_ssl_category());

                    __BINAPI_CB_ON_ERROR(cb, error_code);
                    schedule_reconnect(std::move(cb), std::move(holder));
                    return;
                }

                boost::asio::async_connect(
                    m_ws->next_layer().next_layer(),
                    res.begin(),
                    res.end(),
                    boost::asio::bind_executor(
                        m_strand,
                        [this, cb = std::move(cb), holder = std::move(holder)](boost::system::error_code ec, boost::asio::ip::tcp::resolver::iterator) mutable
                        {
                if ( ec ) {
                    if ( !m_stop_requested ) { __BINAPI_CB_ON_ERROR(cb, ec); }
                    schedule_reconnect(std::move(cb), std::move(holder));
                } else {
                    on_connected(std::move(cb), std::move(holder));
                }
                        }));
            }
            void on_connected(on_message_received_cb cb, holder_type holder)
            {
                m_ws->control_callback(
                    [this](boost::beast::websocket::frame_type kind, boost::beast::string_view payload) mutable
                    {
                        // control_callback is for control frames (ping/pong/close).
                        // Reply to pings only; Beast handles the rest.
                        if (kind == boost::beast::websocket::frame_type::ping)
                        {
                            boost::beast::websocket::ping_data data;
                            data.append(payload.data(), payload.size());

                            m_ws->async_pong(
                                std::move(data),
                                boost::asio::bind_executor(
                                    m_strand,
                                    [](boost::beast::error_code ec)
                                    {
                                        (void)ec;
                                    }));
                        }
                    });
                m_ws->next_layer().async_handshake(
                    boost::asio::ssl::stream_base::client,
                    boost::asio::bind_executor(
                        m_strand,
                        [this, cb = std::move(cb), holder = std::move(holder)](boost::system::error_code ec) mutable
                        {
                if ( ec ) {
                    if ( !m_stop_requested ) { __BINAPI_CB_ON_ERROR(cb, ec); }
                    schedule_reconnect(std::move(cb), std::move(holder));
                } else {
                    on_async_ssl_handshake(std::move(cb), std::move(holder));
                 //   m_ws.write("aaa");
                }
                        }));
            }
            void on_async_ssl_handshake(on_message_received_cb cb, holder_type holder)
            {
                m_ws->async_handshake(
                    m_host,
                    m_target,
                    boost::asio::bind_executor(
                        m_strand,
                        [this, cb = std::move(cb), holder = std::move(holder)](boost::system::error_code ec) mutable
                        { start_read(ec, std::move(cb), std::move(holder)); }));
            }

            void start_read(boost::system::error_code ec, on_message_received_cb cb, holder_type holder)
            {
        //        std::cout << "OnRead" << std::endl;

                if (ec)
                {
                    if (!m_stop_requested)
                    {
                        __BINAPI_CB_ON_ERROR(cb, ec);
                    }

                    schedule_reconnect(std::move(cb), std::move(holder));
                    return;
                }

                m_reconnecting.store(false, std::memory_order_release);

                if (m_reconnect_inflight.exchange(false, std::memory_order_acq_rel))
                {
                    std::cout << "websocket(" << this << "): reconnected successfully, host=" << m_host
                              << ", port=" << m_port << ", target=" << m_target << std::endl;
                }

                m_ws->async_read(
                    m_buf,
                    boost::asio::bind_executor(
                        m_strand,
                        [this, cb = std::move(cb), holder = std::move(holder)](boost::system::error_code ec, std::size_t rd) mutable
                        { on_read(ec, rd, std::move(cb), std::move(holder)); }));
            }
            void on_read(boost::system::error_code ec, std::size_t rd, on_message_received_cb cb, holder_type holder)
            {
                if (ec)
                {
                    if (!m_stop_requested)
                    {
                        __BINAPI_CB_ON_ERROR(cb, ec);
                    }

                    schedule_reconnect(std::move(cb), std::move(holder));
                    return;
                }

                auto size = m_buf.size();
                assert(size == rd);

                std::string strbuf;
                strbuf.reserve(size);

                for (const auto &it : m_buf.data())
                {
                    strbuf.append(static_cast<const char *>(it.data()), it.size());
                }
                m_buf.consume(m_buf.size());

                bool ok = cb(nullptr, 0, std::string{}, strbuf.data(), strbuf.size());
           //     std::cout << "ccc" << std::endl;
                if (m_first && !m_subList.empty())
                {
                    for(const auto& c:m_subList){
                        std::stringstream ss;
                        ss << "[\"{\\\"_event\\\":\\\"bulk-subscribe\\\",\\\"tzID\\\":\\\"8\\\",\\\"message\\\":\\\"pid-";
                        ss << c << ":\\\"}\"]";
                        boost::system::error_code w_ec;
                        m_ws->write(boost::asio::buffer(ss.str()), w_ec);
                    }

                    auto holder_for_timers = holder;
                    m_deferred_timer.expires_after(std::chrono::seconds(1));
                    m_deferred_timer.async_wait(
                        boost::asio::bind_executor(
                            m_strand,
                            [this, holder_for_timers](boost::system::error_code t_ec) mutable
                            {
                                if (t_ec || m_stop_requested || !m_running.load(std::memory_order_relaxed))
                                {
                                    return;
                                }

                                auto msg = std::make_shared<std::string>(
                                    "[\"{\\\"_event\\\":\\\"UID\\\",\\\"UID\\\":0}\"]");
                                m_ws->async_write(
                                    boost::asio::buffer(*msg),
                                    boost::asio::bind_executor(
                                        m_strand,
                                        [this, holder_for_timers, msg](boost::system::error_code w_ec, std::size_t /*wr*/) mutable
                                        {
                                            if (w_ec || m_stop_requested || !m_running.load(std::memory_order_relaxed))
                                            {
                                                return;
                                            }
                                            send_heartbeat(holder_for_timers);
                                        }));
                            }));

                    m_first = false;
                }
                if (!ok)
                {
                    stop();
                }
                else
                {
                    start_read(boost::system::error_code{}, std::move(cb), std::move(holder));
                }
            }

            boost::asio::io_context &m_ioctx;
            boost::asio::strand<boost::asio::io_context::executor_type> m_strand;
            boost::asio::ssl::context m_ssl;
            boost::asio::ip::tcp::resolver m_resolver;
            std::unique_ptr<ws_stream_t> m_ws;
            boost::beast::multi_buffer m_buf;
            std::string m_host;
            std::string m_port;
            std::string m_target;
            bool m_stop_requested;
            boost::asio::steady_timer m_deferred_timer;
            boost::asio::steady_timer m_heartbeat_timer;
            boost::intrusive::set_member_hook<> m_intrusive_set_hook;
            bool m_first = true;
            std::atomic<bool> m_running;
            std::atomic<bool> m_reconnecting{false};
            std::atomic<bool> m_reconnect_inflight{false};
            std::atomic<std::uint64_t> m_reconnect_count{0};
            std::vector<uint32_t> m_subList;
        };

        struct websocket_id_getter
        {
            using type = const void *;
            type operator()(const websocket &sock) const { return std::addressof(sock); }
        };

        /*************************************************************************************************/
        /*************************************************************************************************/
        /*************************************************************************************************/

        struct websockets::impl
        {
            impl(boost::asio::io_context &ioctx, std::string host, std::string port, on_wsb_message_received_cb cb)
                : m_ioctx{ioctx}, m_host{std::move(host)}, m_port{std::move(port)}, m_on_message{std::move(cb)}, m_set{}
            {
            }
            ~impl()
            {
                unsubscribe_all();
            }

            static std::string make_channel_name(const char *pair, const char *channel)
            {
                std::string res{"/ws/"};
                if (pair)
                {
                    res += pair;
                    if (*pair != '!')
                    {
                        boost::algorithm::to_lower(res);
                    }

                    res += '@';
                }

                res += channel;

                return res;
            }

            websockets::handle simple_hand_shake(const char *channel, on_message_received_cb wscb, const std::vector<uint32_t>& channels = {})
            {
                const auto deleter = [this](websocket *ws)
                {
                    if (ws->m_intrusive_set_hook.is_linked())
                    {
                        m_set.erase(m_set.iterator_to(*ws));
                    }

                    delete ws;
                };
                std::shared_ptr<websocket> ws{new websocket(m_ioctx, channels), deleter};

                auto *ptr = ws.get();
                ptr->start(
                    m_host, m_port, channel, std::move(wscb), std::move(ws));

                m_set.insert(*ptr);

                return ptr;
            }

            websockets::handle simple_hand_shake(const char *channel)
            {
                const auto deleter = [this](websocket *ws)
                {
                    if (ws->m_intrusive_set_hook.is_linked())
                    {
                        m_set.erase(m_set.iterator_to(*ws));
                    }

                    delete ws;
                };
                std::shared_ptr<websocket> ws{new websocket(m_ioctx), deleter};

                auto wscb = [](const char *fl, int ec, std::string errmsg, const char *ptr, std::size_t size) -> bool
                {
                    if (ec)
                    {

                        std::fprintf(stderr, "%s\n", errmsg.c_str());
                        std::fflush(stderr);

                        return false;
                    }
                    else
                    {
                        boost::string_view sv(ptr);
                        std::size_t a = sv.find("last_numeric");
                        if (a != std::string::npos)
                        {
                            std::size_t beg = sv.find_first_of(":", a);
                            std::size_t edn = sv.find_first_of(",", a);
                            double value = boost::lexical_cast<double>(sv.substr(beg + 1, edn - beg - 1));
                            std::cout << value << std::endl;
                        }
                        std::size_t b = sv.find("pid-");
                        if( b!= std::string::npos)
                        {
                            std::size_t beg = sv.find_first_of("\"",b);
                            std::size_t edn = sv.find_first_of(":",b);
                            int id  = boost::lexical_cast<int>(sv.substr(beg + 1, edn - beg - 1));
                            std::cout << id << std::endl;

                        }

                        //  std::cout << std::endl;
                        std::cout << size << std::endl;
                        std::fprintf(stdout, "hello");
                        std::fprintf(stdout, "%s\n", fl);
                        std::fprintf(stdout, "%s\n", ptr);
                    }
                    return true;
                };

                auto *ptr = ws.get();
                ptr->start(
                    m_host, m_port, channel, std::move(wscb), std::move(ws));

                m_set.insert(*ptr);

                return ptr;
            }

            template <typename F>
            websockets::handle start_channel(const char *pair, const char *channel, F cb)
            {
                using args_tuple = typename boost::callable_traits::args<F>::type;
                using message_type = typename std::tuple_element<3, args_tuple>::type;

                std::cout << "start_channel: pair=" << (pair ? pair : "null") << ", channel=" << channel << std::endl;
                const auto deleter = [this](websocket *ws)
                {
                    if (ws->m_intrusive_set_hook.is_linked())
                    {
                        m_set.erase(m_set.iterator_to(*ws));
                    }

                    delete ws;
                };
                std::shared_ptr<websocket> ws{new websocket(m_ioctx), deleter};
                std::string schannel = make_channel_name(pair, channel);

                auto wscb = [this, schannel, cb = std::move(cb)](const char *fl, int ec, std::string errmsg, const char *ptr, std::size_t size) -> bool
                {
                    // std::cout << errmsg << std::endl;
                    // std::cout << ptr << std::endl;
                    if (ec)
                    {
                        try
                        {
                            cb(fl, ec, std::move(errmsg), message_type{});
                        }
                        catch (const std::exception &ex)
                        {
                            std::fprintf(stderr, "%s: %s\n", __MAKE_FILELINE, ex.what());
                            std::fflush(stderr);
                        }

                        return false;
                    }

                    const flatjson::fjson json{ptr, size};
                    if (json.is_object() && binapi::rest::is_api_error(json))
                    {
                        auto error = binapi::rest::construct_error(json);
                        auto ecode = error.first;
                        auto emsg = std::move(error.second);

                        try
                        {
                            message_type message{};
                            return cb(__MAKE_FILELINE, ecode, std::move(emsg), std::move(message));
                        }
                        catch (const std::exception &ex)
                        {
                            std::fprintf(stderr, "%s: %s\n", __MAKE_FILELINE, ex.what());
                            std::fflush(stderr);
                        }
                    }

                    try
                    {
                        if (m_on_message)
                        {
                            m_on_message(schannel.c_str(), ptr, size);
                        }
                    }
                    catch (const std::exception &ex)
                    {
                        std::fprintf(stderr, "%s: %s\n", __MAKE_FILELINE, ex.what());
                        std::fflush(stderr);
                    }

                    try
                    {
                        message_type message = message_type::construct(json);
                        return cb(fl, ec, std::move(errmsg), std::move(message));
                    }
                    catch (const std::exception &ex)
                    {
                        std::fprintf(stderr, "%s: %s\n", __MAKE_FILELINE, ex.what());
                        std::fflush(stderr);
                    }

                    return false;
                };

                auto *ptr = ws.get();
                ptr->start(
                    m_host, m_port, schannel, std::move(wscb), std::move(ws));
                std::cout << schannel << std::endl;

                m_set.insert(*ptr);

                return ptr;
            }

            template <typename F>
            void stop_channel_impl(handle h, F f)
            {
                auto it = m_set.find(h);
                if (it == m_set.end())
                {
                    return;
                }

                auto *ws = static_cast<websocket *>(&(*it));
                f(ws);

                m_set.erase(it);
            }

            void stop_channel(handle h)
            {
                return stop_channel_impl(h, [](auto sp)
                                         { sp->stop(); });
            }
            void async_stop_channel(handle h)
            {
                return stop_channel_impl(h, [](auto sp)
                                         { sp->async_stop(); });
            }

            template <typename F>
            void unsubscribe_all_impl(F f)
            {
                for (auto it = m_set.begin(); it != m_set.end();)
                {
                    auto *ws = static_cast<websocket *>(&(*it));
                    f(ws);

                    it = m_set.erase(it);
                }
            }
            void unsubscribe_all()
            {
                return unsubscribe_all_impl([](auto sp)
                                            { sp->stop(); });
            }
            void async_unsubscribe_all()
            {
                return unsubscribe_all_impl([](auto sp)
                                            { sp->async_stop(); });
            }

            boost::asio::io_context &m_ioctx;
            std::string m_host;
            std::string m_port;
            on_wsb_message_received_cb m_on_message;
            boost::intrusive::set<
                websocket, boost::intrusive::key_of_value<websocket_id_getter>, boost::intrusive::member_hook<websocket, boost::intrusive::set_member_hook<>, &websocket::m_intrusive_set_hook>>
                m_set;
        };

        /*************************************************************************************************/

        websockets::websockets(
            boost::asio::io_context &ioctx, std::string host, std::string port, on_wsb_message_received_cb cb)
            : pimpl{std::make_unique<impl>(ioctx, std::move(host), std::move(port), std::move(cb))}
        {
        }

        websockets::~websockets()
        {
        }

        /*************************************************************************************************/

        websockets::handle websockets::part_depth(const char *pair, e_levels level, e_freq freq, on_part_depths_received_cb cb)
        {
            std::string ch = "depth";
            ch += std::to_string(static_cast<std::size_t>(level));
            ch += "@";
            ch += std::to_string(static_cast<std::size_t>(freq)) + "ms";
            return pimpl->start_channel(pair, ch.c_str(), std::move(cb));
        }

        websockets::handle websockets::simple_hand_shake(const char *channel)
        {
            return pimpl->simple_hand_shake(channel);
        }

        websockets::handle websockets::simple_hand_shake(const char *channel, on_message_received_cb cb, std::vector<uint32_t> channels)
        {
            return pimpl->simple_hand_shake(channel, std::move(cb), channels);
        }

        /*************************************************************************************************/
        websockets::handle websockets::diff_depth(const char *pair, e_freq freq, on_diff_depths_received_cb cb)
        {
            std::string ch = "depth@" + std::to_string(static_cast<std::size_t>(freq)) + "ms";
            return pimpl->start_channel(pair, ch.c_str(), std::move(cb));
        }

        /*************************************************************************************************/

        websockets::handle websockets::klines(const char *pair, const char *period, on_kline_received_cb cb)
        {
            static const auto switch_ = [](const char *period) -> const char *
            {
                const auto hash = fnv1a(period);
                switch (hash)
                {
                // mins
                case fnv1a("1m"):
                    return "kline_1m";
                case fnv1a("3m"):
                    return "kline_3m";
                case fnv1a("5m"):
                    return "kline_5m";
                case fnv1a("15m"):
                    return "kline_15m";
                case fnv1a("30m"):
                    return "kline_30m";
                // hours
                case fnv1a("1h"):
                    return "kline_1h";
                case fnv1a("2h"):
                    return "kline_2h";
                case fnv1a("4h"):
                    return "kline_4h";
                case fnv1a("6h"):
                    return "kline_6h";
                case fnv1a("8h"):
                    return "kline_8h";
                case fnv1a("12h"):
                    return "kline_12h";
                // days
                case fnv1a("1d"):
                    return "kline_1d";
                case fnv1a("3d"):
                    return "kline_3d";
                // other
                case fnv1a("1w"):
                    return "kline_1w";
                case fnv1a("1M"):
                    return "kline_1M";
                //
                default:
                    return nullptr;
                }
            };

            const char *p = switch_(period);
            assert(p != nullptr);

            return pimpl->start_channel(pair, p, std::move(cb));
        }

        /*************************************************************************************************/

        websockets::handle websockets::trade(const char *pair, on_trade_received_cb cb)
        {
            return pimpl->start_channel(pair, "trade", std::move(cb));
        }

        /*************************************************************************************************/

        websockets::handle websockets::agg_trade(const char *pair, on_agg_trade_received_cb cb)
        {
            return pimpl->start_channel(pair, "aggTrade", std::move(cb));
        }

        /*************************************************************************************************/

        websockets::handle websockets::force_order(const char *pair, on_force_order_received_cb cb)
        {
            return pimpl->start_channel(pair, "forceOrder", std::move(cb));
        }

        /*************************************************************************************************/

        websockets::handle websockets::mini_ticker(const char *pair, on_mini_ticker_received_cb cb)
        {
            return pimpl->start_channel(pair, "miniTicker", std::move(cb));
        }

        websockets::handle websockets::mini_tickers(on_mini_tickers_received_cb cb)
        {
            return pimpl->start_channel("!miniTicker", "arr", std::move(cb));
        }

        /*************************************************************************************************/

        websockets::handle websockets::market(const char *pair, on_market_received_cb cb)
        {
            return pimpl->start_channel(pair, "ticker", std::move(cb));
        }

        websockets::handle websockets::markets(on_markets_received_cb cb)
        {
            return pimpl->start_channel("!ticker", "arr", std::move(cb));
        }

        /*************************************************************************************************/

        websockets::handle websockets::book(const char *pair, on_book_received_cb cb)
        {
            return pimpl->start_channel(pair, "bookTicker", std::move(cb));
        }

        websockets::handle websockets::books(on_books_received_cb cb)
        {
            return pimpl->start_channel(nullptr, "!bookTicker", std::move(cb));
        }

        /*************************************************************************************************/

        websockets::handle websockets::userdata(
            const char *lkey, on_account_update_cb account_update, on_balance_update_cb balance_update, on_order_update_cb order_update, on_key_expiry_cb key_expiry)
        {
            auto cb = [acb = std::move(account_update), 
                       bcb = std::move(balance_update), 
                       ocb = std::move(order_update),
                       kcb = std::move(key_expiry)](const char *fl, int ec, std::string errmsg, userdata::userdata_stream_t msg)
            {
                std::cout << "userdata stream" << std::endl;

                if (ec)
                {
                    acb(fl, ec, errmsg, userdata::account_update_t{});
                    bcb(fl, ec, errmsg, userdata::balance_update_t{});
                    ocb(fl, ec, std::move(errmsg), userdata::order_update_t{});

                    return false;
                }

                const flatjson::fjson json{msg.data.c_str(), msg.data.length()};
                assert(json.contains("e"));
                const auto e = json.at("e");
                const auto es = e.to_sstring();
                const auto ehash = fnv1a(es.data(), es.size());
                switch (ehash)
                {
                case fnv1a("outboundAccountPosition"):
                {
                    userdata::account_update_t res = userdata::account_update_t::construct(json);
                    return acb(fl, ec, std::move(errmsg), std::move(res));
                }
                case fnv1a("ACCOUNT_UPDATE"):
                {
                    userdata::account_update_t res = userdata::account_update_t::construct2(json);
                    return acb(fl, ec, std::move(errmsg), std::move(res)); 
                }
                case fnv1a("balanceUpdate"):
                {
                    userdata::balance_update_t res = userdata::balance_update_t::construct(json);
                    return bcb(fl, ec, std::move(errmsg), std::move(res));
                }
                case fnv1a("executionReport"):
                {
                    userdata::order_update_t res = userdata::order_update_t::construct(json);
                    return ocb(fl, ec, std::move(errmsg), std::move(res));
                }
                case fnv1a("ORDER_TRADE_UPDATE"):
                {
                    // Futures order update
                    userdata::order_update_t res = userdata::order_update_t::construct2(json);
                    return ocb(fl, ec, std::move(errmsg), std::move(res));
                }
                case fnv1a("listStatus"):
                {
                    assert(!"not implemented");
                    return false;
                }
                case fnv1a("TRADE_LITE"):
                {
                    return true;
                }
                case fnv1a("listenKeyExpired"):
                {
                    return kcb();
                }
                default:
                {
                    std::cout << msg.data << std::endl;
                    assert(!"unreachable");
                    return false;
                }
                }

                return false;
            };

            return pimpl->start_channel(nullptr, lkey, std::move(cb));
        }

        /*************************************************************************************************/

        void websockets::unsubscribe(const handle &h) { return pimpl->stop_channel(h); }
        void websockets::async_unsubscribe(const handle &h) { return pimpl->async_stop_channel(h); }

        void websockets::unsubscribe_all() { return pimpl->unsubscribe_all(); }
        void websockets::async_unsubscribe_all() { return pimpl->async_unsubscribe_all(); }

        /*************************************************************************************************/
        /*************************************************************************************************/
        /*************************************************************************************************/

    } // ns ws
} // ns binapi
