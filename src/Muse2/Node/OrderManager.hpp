#pragma once
#include <Muse2/Common/NodeBase.hpp>
#include <Muse2/StdSig/AggTradeSignal.hpp>
#include <Muse2/StdSig/OrderUpdateSignal.hpp>
#include <Muse2/StdSig/FloatSignal.hpp>
#include <Muse2/StdSig/FloatVectorSignal.hpp>
#include <Muse2/Util/RingBuffer.hpp>

#include <string>
#include <vector>
#include <array>
#include <unordered_map>
#include <binapi/api.hpp>
#include <binapi/fapi.hpp>
#include <binapi/types.hpp>
#include <boost/asio/io_context.hpp>
#include <utility>
#include <cstdint>
#include <chrono>

namespace muse2::comp
{
    using api_type = binapi::rest::fapi;
  struct OrderManagerMissingOrderTestAccess;
    class OrderManager final : public NodeBase
    {

    public:
        OrderManager(Engine &engine, const tinyxml2::XMLElement &config);

        void startRx() final;
        void preStopRx() final;
        void stopRx() final;

        double& getOpenPos(const SymbolVenueIndex& sbi, Side side)
        {
          return m_openPos[sbi][util::toUnderlying(side)];
        };

        uint64_t& getOpenOrdCount(const SymbolVenueIndex& sbi, Side side)
        {
          return m_openOrderCount[sbi][util::toUnderlying(side)];
        }

    private:
    friend struct OrderManagerMissingOrderTestAccess;
    //     bool onSignal(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SharedSig<PriceBookUpdateSignal>& sigPtr);
    //     muse2::SigName m_input;
    //     muse2::TableSpec m_tableSpec;
    //     muse2::SymbolIndexedTable::ColumnHandle<double> m_decayWeightTable;
    //     std::vector<std::vector<muse2::Price>> m_topLevels;
    //     std::vector<std::vector<double>> m_topSizes;
        std::vector<std::array<std::array<TradingOrder,10>,2>> m_orderMap;

        struct OrderTtlCancel
        {
          NanoTimestamp deadline;
          SymbolVenueIndex symbolVenueIndex;
          Side side;
          OrderID orderId;
        };


    struct RingBufPayload
    {
      SigName sigName;
      SymbolVenueIndex symbolIndex;
      SharedSig<OrderUpdateSignal> data;

      RingBufPayload() = default;

      RingBufPayload(SigName name, SymbolVenueIndex index, SharedSig<OrderUpdateSignal> d)
        : sigName(name), symbolIndex(index), data(std::move(d))
      {}
    };

    bool m_async;
    std::atomic<bool> m_running = false;
    std::thread m_orderManagerThread;
    util::SpinMutex m_mutex;
    boost::asio::io_context m_ioctx;
    std::unique_ptr<api_type> m_api;
    std::string m_apiKey,m_secret;
    std::string m_host;
    std::string m_port;
    std::uint32_t m_newOrderRecvWindowMs = 100;
    std::uint32_t m_maxOrderLifetimeSec = 20;
    std::vector<OrderTtlCancel> m_ttlCancels;
    std::vector<std::array<double,2>> m_openPos;
    std::vector<std::array<uint64_t,2>> m_openOrderCount;


    using RingBuffer = util::BlockingRingBuffer<RingBufPayload, util::SpinMutex, util::NoOpMutex>;

    RingBuffer m_ringBuffer;
    bool onUpdate(const SigName& sigName, SymbolVenueIndex symbolIndex, const SharedSig<OrderUpdateSignal>& sigPtr);
    bool isTerminal(const OrderStatus& os);
    bool onSignal(const SigName& sigName, SymbolVenueIndex symbolIndex, const SharedSig<OrderUpdateSignal>& sigPtr);
    bool shouldForgetMissingOrder(int errorCode) const;
    void removeOrderFromLocalState(SymbolVenueIndex symbolVenueIndex, TradingOrder& order);
    void orderHandling(const SigName& sigName, SymbolVenueIndex symbolIndex, const SharedSig<OrderUpdateSignal>& data);
    void drainPendingOrders();
    void cancelOpenOrdersOnShutdown();
    void runOrderHandling();
    void processOrderTtls();

    };
}