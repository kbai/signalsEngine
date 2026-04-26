#include "UserData.hpp"
#include <boost/utility/string_view.hpp>
#include <chrono>

namespace muse2::comp
{

    UserData::UserData(Engine &engine, const tinyxml2::XMLElement &config) : NodeBase(engine, config)
    {

        SigName outputSigName;
        SigName outputPBSigName;
        SigName ordUpdateSigName;
        SigName resetTimerName;

        XMLConfig::parseAttribute(config, "OutputSig", outputSigName, SigName("UserData"));
        XMLConfig::parseAttribute(config, "OutputPriceBookSig", outputPBSigName, SigName("PBUpdate"));
        XMLConfig::parseAttribute(config, "IsFuture", m_isFuture, uint64_t(0));
        XMLConfig::parseAttribute(config, "Host", m_host, std::string("api.binance.com"));
        XMLConfig::parseAttribute(config, "Port", m_port, std::string("443"));
        XMLConfig::parseAttribute(config, "WSHost", m_wshost, std::string("ws.binance.com"));
        XMLConfig::parseAttribute(config, "APIKey", m_apiKey, std::string(""));
        XMLConfig::parseAttribute(config, "Secret", m_secret, std::string(""));
        XMLConfig::parseAttribute(config, "OutputOrdUpdateSig", ordUpdateSigName, SigName("OrdUpdate"));
        XMLConfig::parseAttribute(config, "ResetTimer", resetTimerName, SigName("ResetTimer"));


        m_tradePub = registerSignal<AggTradeSignal>(outputSigName);
        m_pbPub = registerSignal<PriceBookUpdateSignal>(outputPBSigName);
        m_ordPub = registerSignal<OrderUpdateSignal>(ordUpdateSigName);
        m_posConsolidatedPub = registerSignal<PositionSignal>("Position");
        m_wsp = std::make_unique<binapi::ws::websockets>(m_ioctx, m_wshost, m_port);
        m_api = std::make_unique<api_type>(m_ioctx, m_host ,m_port,std::move(m_apiKey), std::move(m_secret) ,10000); // recvWindow
        subscribe<TimerSignal>(resetTimerName, MEMBER_SIGNAL_CB(onTimer));

    }

    bool UserData::onTimer(const SigName &, SymbolVenueIndex symbolVenueIndex, const SharedSig<TimerSignal> &tsig)
    {
        return true;
    }

    bool UserData::onMessage(const char *fl, int ec, std::string errmsg, const char *ptr, std::size_t size)
    {
        // std::cout << "on Message from exchange" << std::endl;
        SymbolVenueIndex sbi;
        const auto engineTime = m_engine.getClock().now();
        const auto now = Clock::nonBulletNow();
        AggTrade td;
        td.size = 0;
        td.price = 14;
        td.exchTime = now;

        //  std::cout << ptr << std::endl;
        boost::string_view sv(ptr);
        std::size_t a = sv.find("last_numeric");
        if (a != std::string::npos)
        {
            std::size_t beg = sv.find_first_of(":", a);
            std::size_t edn = sv.find_first_of(",", a);
            double value = boost::lexical_cast<double>(sv.substr(beg + 1, edn - beg - 1));
            //   std::cout << value << std::endl;
            td.price = value;
        }
        else
        {
            return true;
        }
        std::size_t b = sv.find("pid-");
        if (b != std::string::npos)
        {
            std::size_t beg = sv.find_first_of("-", b);
            std::size_t edn = sv.find_first_of(":", b);
            uint32_t id = boost::lexical_cast<int>(sv.substr(beg + 1, edn - beg - 1));
            if (m_channelMap.find(id) != m_channelMap.end())
            {
                sbi = m_symbolTable.getSymbolIndex(m_channelMap[id]);
            }
            else
            {
                std::cout << id << ",not found" << std::endl;
                return true;
            }
            //   std::cout << id << std::endl;
        }
        else
        {
            return true;
        }
        const auto &tradeSig = m_alloc.makeShared<AggTradeSignal>(engineTime, td);
        m_tradePub.publish(sbi, tradeSig);

        return true;
    }

    bool UserData::connectWebSocket()
    {
        if (!m_api || !m_wsp)
        {
            return false;
        }
        auto st = m_api->server_time();
        std::uint64_t snapshot_time_ms = 0;
        if ( st.ec ) {
            std::cerr << "server_time query failed: ec=" << st.ec << ", errmsg=" << st.errmsg << std::endl;
            snapshot_time_ms = static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::system_clock::now().time_since_epoch()
                ).count()
            );
        } else {
            snapshot_time_ms = st.v.serverTime;
            std::cout << "server_time=" << st.v.serverTime << std::endl << std::endl;
        }

        const auto time = muse2::Clock::TimePoint(muse2::Clock::duration(1000'000 * snapshot_time_ms));
        auto res = m_api->account_info();
        if ( res.ec ) {
            std::cerr << "account_info query failed: ec=" << res.ec << ", errmsg=" << res.errmsg << std::endl;
        } else {
            std::cout << "account_info=" << res.v << std::endl << std::endl;
        }

        auto pos_res = m_api->position_information_v3();

        if (!pos_res)
        {
            std::cerr << "position information v3 query failed: ec=" << pos_res.ec << ", errmsg=" << pos_res.errmsg << std::endl;
        }
        else
        {
            std::cout << "position information v3: " << pos_res.v << std::endl << std::endl;
            for (const auto &kv : pos_res.v.positions)
            {
                const auto &sym = kv.first;
                const auto &pos = kv.second;
                if (sym.empty())
                    continue;

                const auto sbi = m_symbolTable.getSymbolIndex(sym);
                const auto &posConsolidatedSig = m_alloc.makeShared<PositionSignal>(
                    time,
                    (pos.positionAmt).real().convert_to<double>(),
                    (pos.entryPrice).real().convert_to<double>());
                m_posConsolidatedPub.publish(sbi, posConsolidatedSig);
            }
        }

        auto start_uds = m_api->start_user_data_stream();
        std::cout << "start_uds=" << start_uds.v << std::endl << std::endl;
        // assert(start_uds);


        m_wsp->userdata(start_uds.v.listenKey.c_str(),
            [&](const char *fl, int ec, std::string errmsg, binapi::userdata::account_update_t msg) -> bool {
                if ( ec ) {
                    std::cout << "account update: fl=" << fl << ", ec=" << ec << ", errmsg: " << errmsg << ", msg: " << msg << std::endl;
                    return false;
                }

                std::cout << "account update:\n"  <<  msg << std::endl;

                const auto time = muse2::Clock::TimePoint(muse2::Clock::duration(1000'000 * msg.E));


                for(const auto& c: msg.B)
                {
                    // const auto sbi = m_symbolTable.getSymbolIndex(c.second.a);
                    // const auto &posSig = m_alloc.makeShared<FloatSignal>(time, (c.second.f + c.second.l).real().convert_to<double>());
                    const auto sbi = m_symbolTable.getSymbolIndex(c.second.s);
                    const auto &posConsolidatedSig = m_alloc.makeShared<PositionSignal>(
                        time,
                        (c.second.pa).real().convert_to<double>(),
                        (c.second.ep).real().convert_to<double>());
                    m_posConsolidatedPub.publish(sbi, posConsolidatedSig);
                }            
                return true;
            }
            ,[](const char *fl, int ec, std::string errmsg, binapi::userdata::balance_update_t msg) -> bool {
                if ( ec ) {
                    std::cout << "balance update: fl=" << fl << ", ec=" << ec << ", errmsg: " << errmsg << ", msg: " << msg << std::endl;
                    return false;
                }

                std::cout << "balance update:\n"  << std::endl;
                return true;
            }
            ,[&](const char *fl, int ec, std::string errmsg, binapi::userdata::order_update_t msg) -> bool {
                if ( ec ) {
                    std::cout << "order update: fl=" << fl << ", ec=" << ec << ", errmsg: " << errmsg << ", msg: " << msg << std::endl;
                    return false;
                }

                std::cout << "Order Update !" << std::endl;
                const auto sbi = m_symbolTable.getSymbolIndex(msg.s);
                // auto &m_pb = m_engine.getPriceBookForWriting(sbi);
                const auto now = Clock::nonBulletNow();
                const auto engineTime = m_engine.getClock().now();
                // std::cout << "Quote update " << msg << std::endl;
                const auto time = muse2::Clock::TimePoint(muse2::Clock::duration(1000'000 * msg.E));

                const Price price = msg.p;

                const OrderStatus os = parseOrderStatus(msg.X);

                // const OrderID oid = ( os == OrderStatus::Canceled ) ? msg.C:msg.c;
                const OrderID oid = msg.c;

                const Quantity quantity = (Quantity) msg.q;

                const Quantity lastQty = (Quantity) msg.l;

                const Quantity cumQty = (Quantity) msg.z;

                const Price lastPx = msg.L;

                // std::cout << msg << std::endl;
                const Side side = parseOrderSide(msg.S);

                const uint64_t exchOid = msg.i;
                // std::cout <<"Order Side is: " << side << std::endl;
                // std::cout <<"Order Status is: " << os << std::endl;
                TradingOrder to{time, oid, exchOid, side, price, quantity, os, lastPx, lastQty, cumQty, 0};
                const auto &ordSig = m_alloc.makeShared<OrderUpdateSignal>(engineTime, to);
                m_ordPub.publish(sbi, ordSig);

                return true;
            }
            ,[&]()-> bool
            {

                connectWebSocket();
                return true;

            }
        );
        return true;
    }

    void UserData::startTx()
    {
        connectWebSocket();
        m_hbThread = std::thread([&]()
                                 { m_ioctx.run(); });
    // std::this_thread::sleep_for(std::chrono::seconds(5)); 
    // std::cout << "submit orders" << std::endl;

    //            auto neworder = m_api->new_order(
    //         "BNBUSDT"
    //        ,binapi::e_side::buy
    //        ,binapi::e_type::limit
    //        ,binapi::e_time::GTC
    //        ,binapi::e_trade_resp_type::FULL
    //        ,"1.0"
    //        ,"1300"
    //        ,nullptr
    //        ,nullptr
    //        ,nullptr
    //    );
    // std::cout << "neworder=" << neworder.v << std::endl << std::endl;
    }



    void UserData::stopTx()
    {
        m_wsp->unsubscribe_all();
        if (m_hbThread.joinable())
        {
            m_hbThread.join();
        }
    }


    REGISTER_NODE_TYPE({}, "UserData", [](Engine &engine, const tinyxml2::XMLElement &config)
                       { return std::make_unique<UserData>(engine, config); });
}