#include <Muse2/Common/NodeBase.hpp>
#include <Muse2/StdSig/AggTradeSignal.hpp>
#include <Muse2/StdSig/OrderUpdateSignal.hpp>
#include <Muse2/StdSig/BBOSignal.hpp>
#include <Muse2/StdSig/FloatSignal.hpp>
#include <Muse2/StdSig/PositionSignal.hpp>
#include <Muse2/StdSig/ControlSignal.hpp>
#include <Muse2/StdSig/PriceBookCommitSignal.hpp>
#include <Muse2/StdSig/BookImbalanceSignal.hpp>
#include <Muse2/StdSig/TraderParamsSignal.hpp>
#include <Muse2/Util/CompactUUID.hpp>
#include <Muse2/Node/OrderManager.hpp>
#include <Muse2/Util/LPUnorderedMap.hpp>
#include <string>
#include <memory>
#include <vector>
#include <atomic>
#include <cstdint>

namespace muse2::comp
{
    class Trader final : public NodeBase
    {
    public:
        Trader(Engine &engine, const tinyxml2::XMLElement &config);
        void postInitialize() final;

    private:
        bool onPosition(const SigName &, SymbolVenueIndex symbolVenueIndex, const SharedSig<PositionSignal> &psig);
        bool onPriceBookCommit(const SigName &, SymbolVenueIndex symbolVenueIndex, const SharedSig<PriceBookCommitSignal> &sig);
        bool onControl(const SigName &, SymbolVenueIndex symbolVenueIndex, const SharedSig<ControlSignal> &csig);
        bool evaluate(SymbolVenueIndex symbolVenueIndex);
        bool placeLimitOrder(NanoTimestamp time, SymbolVenueIndex symbolVenueIndex, Side side, Quantity qty, Price price);
        bool cancelAllOrders(SymbolVenueIndex symbolVenueIndex, Side side);
        bool getSymbolPair(const SymbolIndex& pair, SymbolIndex &baseSymbol, SymbolIndex &priceSymbol);
        Price roundPricePassive(Price price, Side side, int digits = 2);

        uint64_t m_isFuture = 0;
        OrderManager* m_omg = nullptr;
        std::vector<std::vector<PriceSize>> m_lastBBO;
        util::CompactUUID m_uuidGenerator;
        PubHandle<muse2::comp::OrderUpdateSignal> m_ordPub;
        PubHandle<muse2::comp::BBOSignal> m_myBboPub;
        PubHandle<muse2::comp::TraderParamsSignal> m_paramsPub;
        SigName m_inputFairValueSigName;
        SigName m_inputVolatilitySigName;
        SigName m_inputBTCUSDTMACDSigName;
        SigName m_inputPriceBookCommitSigName;
        SigName m_inputRVB10SigName;
        SigName m_inputRVS10SigName;
        SigName m_inputPositionSigName;
        SigName m_inputBookImbalanceSigName;
        std::atomic<double> m_volMult{1.0};
        std::atomic<double> m_volIntercept{0.0};
        std::atomic<double> m_btcUsdtMacdCoeff{0.0};
        Quantity m_orderSize = 0.1;
        std::atomic<double> m_positionLimit{1.0};
        std::atomic<double> m_positionVolSlope{0.0};
        double m_positionVolMaxMult = 1.0;
        std::unordered_map<uint32_t, muse2::Symbol> m_channelMap{{1035793,"BTC"},{1058267,"ETH"},{1173841,"DOGE"}};
        util::LPUnorderedMap<SymbolIndex, std::pair<SymbolIndex,SymbolIndex>> m_pairCache;

        // Optional allowlist. When filter is active, trade only symbols with mask=true.
        // Sized to SymbolCapacity.
        std::vector<bool> m_tradeSymbolAllowMask;

        // Throttle evaluate() so we don't re-evaluate too frequently.
        // Stores steady_clock nanoseconds since epoch (0 => never evaluated).
        // Sized to SymbolCapacity; indexed by SymbolVenueIndex.
        std::vector<std::atomic<std::int64_t>> m_lastEvalSteadyNs;

        // Reference volatility symbol (BTCUSDT) used for volAdj=max(symVol, btcVol).
        SymbolVenueIndex m_btcUsdtSymbolVenueIndex = SymbolVenueIndex::UNDEFINED;

        std::atomic<bool> m_tradingEnabled{false};
    };
}