#include <Muse2/Common/NodeBase.hpp>
#include <Muse2/StdSig/AggTradeSignal.hpp>
#include <Muse2/StdSig/PriceBookUpdateSignal.hpp>
#include <Muse2/StdSig/PriceBookCommitSignal.hpp>
#include <Muse2/StdSig/BBOSignal.hpp>
#include <Muse2/StdSig/BookImbalanceSignal.hpp>
#include <Muse2/StdSig/OrderUpdateSignal.hpp>
#include <binapi/websocket.hpp>
#include <binapi/types.hpp>
#include <boost/asio/io_context.hpp>
#include <thread>
#include <string>
#include <memory>
#include <vector>
#include <cstdint>

namespace muse2::comp
{
    class ExchangeData final : public NodeBase
    {
        using on_message_received_cb = std::function<
            bool(const char *fl, int ec, std::string errmsg, const char *ptr, std::size_t size)>; // when 'false' returned the stop will called

    public:
        ExchangeData(Engine &engine, const tinyxml2::XMLElement &config);
        void startTx() final;
        void stopTx() final;

    private:
        bool onMessage(const char *fl, int ec, std::string errmsg, const char *ptr, std::size_t size);
        uint64_t m_isFuture = 0;
        boost::asio::io_context m_ioctx;
        std::unique_ptr<binapi::ws::websockets> m_wsp;
        PubHandle<muse2::comp::AggTradeSignal> m_tradePub;
        PubHandle<muse2::comp::PriceBookUpdateSignal> m_pbPub;
        PubHandle<muse2::comp::PriceBookCommitSignal> m_pbCommitPub;
        PubHandle<muse2::comp::BookImbalanceSignal> m_bookImbPub;
        PubHandle<muse2::comp::BBOSignal> m_bboPub;
        PubHandle<muse2::comp::BBOSignal> m_exchBboPub;
        PubHandle<muse2::comp::OrderUpdateSignal> m_liqPub;

        double m_bookDecay = 10.0;
        uint32_t m_bookImbalanceRecalcEvery = 1000;
        std::vector<uint32_t> m_bookImbalanceCommitCount;
        std::vector<double> m_topAskPx;
        std::vector<double> m_topBidPx;
        std::vector<double> m_askWeightedSize;
        std::vector<double> m_bidWeightedSize;
        std::vector<uint8_t> m_askInit;
        std::vector<uint8_t> m_bidInit;

        std::string m_host;
        std::string m_port;
        std::thread m_hbThread;
        std::unordered_map<uint32_t, muse2::Symbol> m_channelMap{{1035793,"BTC"},{1058267,"ETH"},{1173841,"DOGE"}};

        // Optional subscriptions. When empty, no subscriptions are started.
        std::vector<std::string> m_tradeSymbols;
        std::vector<std::string> m_depthSymbols;

        // Optional liquidation (futures forceOrder) subscriptions.
        bool m_enableLiquidations = false;
        std::vector<std::string> m_liqSymbols;
        bool m_printLiquidations = false;
    };
}