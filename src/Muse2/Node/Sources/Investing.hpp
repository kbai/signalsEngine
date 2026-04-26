#include <Muse2/Common/NodeBase.hpp>
#include <Muse2/StdSig/TradeSignal.hpp>
#include <binapi/websocket.hpp>
#include <boost/asio/io_context.hpp>
#include <thread>
#include <string>

namespace muse2::comp
{
    class Investing final : public NodeBase
    {
        using on_message_received_cb = std::function<
            bool(const char *fl, int ec, std::string errmsg, const char *ptr, std::size_t size)>; // when 'false' returned the stop will called

    public:
        Investing(Engine &engine, const tinyxml2::XMLElement &config);
        void startTx() final;
        void stopTx() final;

    private:
        bool onMessage(const char *fl, int ec, std::string errmsg, const char *ptr, std::size_t size);
        static constexpr char *TARGET = "echo/9ed/1ded768b/websocket";
        boost::asio::io_context m_ioctx;
        binapi::ws::websockets m_wsp;
        PubHandle<muse2::comp::TradeSignal> m_tradePub;
        std::thread m_hbThread;
        std::unordered_map<uint32_t, muse2::Symbol> m_channelMap{{1175153,"US500"},{949231,"GOLD"},{1035793,"BTC"},{1058267,"ETH"},{1173841,"DOGE"}};
    };
}