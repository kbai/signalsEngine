#include <Muse2/Common/NodeBase.hpp>
#include <Muse2/Common/MarketDataIO.hpp>
#include <Muse2/StdSig/AggTradeSignal.hpp>
#include <Muse2/StdSig/PriceBookUpdateSignal.hpp>
#include <Muse2/StdSig/PositionSignal.hpp>
#include <Muse2/StdSig/TimerSignal.hpp>
#include <Muse2/StdSig/OrderUpdateSignal.hpp>
#include <binapi/websocket.hpp>
#include <binapi/api.hpp>
#include <binapi/fapi.hpp>
#include <binapi/types.hpp>
#include <boost/asio/io_context.hpp>
#include <thread>
#include <string>
#include <memory>
#include <unordered_map>

namespace muse2::comp
{
    using api_type = binapi::rest::fapi;
    class UserData final : public NodeBase
    {
        using on_message_received_cb = std::function<
            bool(const char *fl, int ec, std::string errmsg, const char *ptr, std::size_t size)>; // when 'false' returned the stop will called

    public:
        UserData(Engine &engine, const tinyxml2::XMLElement &config);
        void startTx() final;
        void stopTx() final;

    private:
        bool onTimer(const SigName &, SymbolVenueIndex symbolVenueIndex, const SharedSig<TimerSignal> &tsig);
        bool onMessage(const char *fl, int ec, std::string errmsg, const char *ptr, std::size_t size);
        bool connectWebSocket();
        static constexpr char *TARGET = "echo/9ed/1ded768b/websocket";
        uint64_t m_isFuture = 0;
        boost::asio::io_context m_ioctx;
        std::unique_ptr<binapi::ws::websockets> m_wsp;
        std::unique_ptr<api_type> m_api; // used for verify account info
        PubHandle<muse2::comp::AggTradeSignal> m_tradePub;
        PubHandle<muse2::comp::PriceBookUpdateSignal> m_pbPub;
        PubHandle<muse2::comp::OrderUpdateSignal> m_ordPub;
        PubHandle<muse2::comp::PositionSignal> m_posConsolidatedPub;
        std::string m_host;
        std::string m_wshost;
        std::string m_port;
        std::string m_apiKey;
        std::string m_secret;
        std::thread m_hbThread;
        std::unordered_map<uint32_t, muse2::Symbol> m_channelMap{{1035793,"BTC"},{1058267,"ETH"},{1173841,"DOGE"}};

    };
}