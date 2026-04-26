#include "Trader.hpp"
#include <Muse2/Util/Misc.hpp>
#include <string>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <chrono>
#include <limits>
#include <log4cxx/logger.h>

namespace muse2::comp
{

        Trader::Trader(Engine &engine, const tinyxml2::XMLElement &config)
                : NodeBase(engine, config),
                    m_lastBBO(2, std::vector<PriceSize>(m_symbolTable.getSymbolCapacity())),
                    m_lastEvalSteadyNs(m_symbolTable.getSymbolCapacity())
    {

                for (auto &v : m_lastEvalSteadyNs)
                    v.store(0, std::memory_order_relaxed);

        SigName outputOrdSigName;
        SigName outputMyBBOSigName;
        SigName outputParamsSigName;

        // XMLConfig::parseAttribute(config, "OutputSig", outputSigName, SigName("UserData"));
        // XMLConfig::parseAttribute(config, "OutputPriceBookSig", outputPBSigName, SigName("PBUpdate"));
        // XMLConfig::parseAttribute(config, "IsFuture", m_isFuture, uint64_t(0));

        uint64_t enableTrading = 0;
        XMLConfig::parseAttribute(config, "EnableTrading", enableTrading, uint64_t(0));

        // Optional symbol allowlist.
        // - Symbols: when set, trade only these symbols.
        m_tradeSymbolAllowMask.assign(m_symbolTable.getSymbolCapacity(), false);

        std::string symbolsCsv;
        XMLConfig::parseAttribute(config, "Symbols", symbolsCsv, std::string(""));
        auto tradeSymbols = muse2::util::parseSymbolList(symbolsCsv);

        // Always enforce allowlist:
        // - If Symbols is empty => allowlist stays empty => no trading for any symbol.
        // - If Symbols is set => trade only those configured symbols.
        if (symbolsCsv.empty())
        {
            LOG4CXX_WARN(m_logger, "Trader: Symbols not set; trading disabled for all symbols");
        }
        else
        {
            for (const auto &sym : tradeSymbols)
            {
                const muse2::Symbol symbol(sym);
                if (!m_symbolTable.hasSymbol(symbol))
                {
                    std::cout << "Trader: symbol '" << sym << "' not configured in SymbolTable; skipping" << std::endl;
                    continue;
                }
                const auto idx = m_symbolTable.lookupSymbolIndex(symbol);
                if (idx.ok() && idx.get() < m_tradeSymbolAllowMask.size())
                {
                    LOG4CXX_INFO(m_logger, "Trader: allowing trading for symbol: " << sym);
                    m_tradeSymbolAllowMask[idx.get()] = true;
                }
            }

            const bool anyAllowed = std::any_of(
                m_tradeSymbolAllowMask.begin(),
                m_tradeSymbolAllowMask.end(),
                [](bool v)
                { return v; });
            if (!anyAllowed)
            {
                LOG4CXX_WARN(m_logger, "Trader: Symbols set but none matched SymbolTable; trading disabled for all symbols");
            }
        }

        XMLConfig::parseAttribute(config, "InputFairValueSig", m_inputFairValueSigName, SigName("FairValueSignal"));
        XMLConfig::parseAttribute(config, "InputVolatilitySig", m_inputVolatilitySigName, SigName("VolatilitySignal"));
        XMLConfig::parseAttribute(config, "InputBTCUSDTMACDSig", m_inputBTCUSDTMACDSigName, SigName("MACD"));
        XMLConfig::parseAttribute(config, "InputPriceBookCommitSig", m_inputPriceBookCommitSigName, SigName("Book"));
        XMLConfig::parseAttribute(config, "InputRVB10Sig", m_inputRVB10SigName, SigName("RVB10"));
        XMLConfig::parseAttribute(config, "InputRVS10Sig", m_inputRVS10SigName, SigName("RVS10"));
        XMLConfig::parseAttribute(config, "InputPositionSig", m_inputPositionSigName, SigName("Position"));
        XMLConfig::parseAttribute(config, "InputBookImbalanceSig", m_inputBookImbalanceSigName, SigName("BookImbalance"));
        {
            double volMultCfg = 1.0;
            XMLConfig::parseAttribute(config, "VolMult", volMultCfg, 1.0);
            m_volMult.store(volMultCfg, std::memory_order_relaxed);
        }
        {
            double volInterceptCfg = 0.0;
            XMLConfig::parseAttribute(config, "VolIntercept", volInterceptCfg, 0.0);
            m_volIntercept.store(volInterceptCfg, std::memory_order_relaxed);
        }
        {
            double btcUsdtMacdCoeffCfg = 0.0;
            XMLConfig::parseAttribute(config, "BTCUSDTMACDCoeff", btcUsdtMacdCoeffCfg, 0.0);
            m_btcUsdtMacdCoeff.store(btcUsdtMacdCoeffCfg, std::memory_order_relaxed);
        }
        XMLConfig::parseAttribute(config, "OrderSize", m_orderSize, Quantity(0.1));
        {
            double positionLimitCfg = 1.0;
            XMLConfig::parseAttribute(config, "PositionLimit", positionLimitCfg, 1.0);
            m_positionLimit.store(positionLimitCfg, std::memory_order_relaxed);
        }
        {
            double slopeCfg = 0.0;
            XMLConfig::parseAttribute(config, "PositionVolSlope", slopeCfg, 0.0);
            m_positionVolSlope.store(slopeCfg, std::memory_order_relaxed);
        }
        XMLConfig::parseAttribute(config, "PositionVolMaxMult", m_positionVolMaxMult, 1.0);
        XMLConfig::parseAttribute(config, "OutputOrdSig", outputOrdSigName, SigName("OrdReq"));
        XMLConfig::parseAttribute(config, "OutputMyBBOSig", outputMyBBOSigName, SigName("MyBBO"));
        XMLConfig::parseAttribute(config, "OutputParamsSig", outputParamsSigName, SigName("TraderParams"));
        subscribe<PriceBookCommitSignal>(m_inputPriceBookCommitSigName, MEMBER_SIGNAL_CB(onPriceBookCommit));
        subscribe<PositionSignal>(m_inputPositionSigName, MEMBER_SIGNAL_CB(onPosition));

        SigName inputControlSigName;
        XMLConfig::parseAttribute(config, "InputControlSig", inputControlSigName, SigName("Control"));
        subscribe<ControlSignal>(inputControlSigName, MEMBER_SIGNAL_CB(onControl));

        m_ordPub = registerSignal<OrderUpdateSignal>(outputOrdSigName);
        m_myBboPub = registerSignal<BBOSignal>(outputMyBBOSigName);
        m_paramsPub = registerSignal<TraderParamsSignal>(outputParamsSigName);

        // Default disabled unless explicitly enabled via config or ControlSignal.
        m_tradingEnabled.store(enableTrading != 0, std::memory_order_relaxed);
        if (enableTrading == 0)
            LOG4CXX_WARN(m_logger, "Trader: EnableTrading not set (or 0); trading disabled by default");

        // Resolve BTCUSDT once for reference-volatility usage.
        // We intentionally use the venueless mapping (venueIndex=0) because this
        // pipeline primarily uses SymbolIndex values cast into SymbolVenueIndex.
        {
            const Symbol btcUsdt("BTCUSDT");
            const auto btcIdx = m_symbolTable.lookupSymbolIndex(btcUsdt);
            if (btcIdx.ok())
                m_btcUsdtSymbolVenueIndex = m_symbolTable.toVenuelessSymbolVenueIndex(btcIdx);
        }
    }

    void Trader::postInitialize()
    {
        const auto& om = reinterpret_cast<OrderManager*>(m_engine.getNodeByName("OrderManager"));
        m_omg = om;
    }

    bool Trader::onControl(const SigName &, SymbolVenueIndex, const SharedSig<ControlSignal> &csig)
    {
        if (!csig)
            return true;
        m_tradingEnabled.store(csig->enabled != 0, std::memory_order_relaxed);

        // Optional runtime override; when <= 0, treat as "unset" and keep existing value.
        if (csig->volMult > 0.0)
            m_volMult.store(csig->volMult, std::memory_order_relaxed);

        // Optional runtime override; any finite value is accepted.
        if (std::isfinite(csig->volIntercept))
            m_volIntercept.store(csig->volIntercept, std::memory_order_relaxed);

        // Optional runtime override; when <= 0, treat as "unset" and keep existing value.
        if (csig->maxPosition > 0.0)
            m_positionLimit.store(csig->maxPosition, std::memory_order_relaxed);

        // Optional runtime override; when non-finite, treat as "unset".
        if (std::isfinite(csig->positionVolSlope))
            m_positionVolSlope.store(csig->positionVolSlope, std::memory_order_relaxed);

        if (std::isfinite(csig->btcUsdtMacdCoeff))
            m_btcUsdtMacdCoeff.store(csig->btcUsdtMacdCoeff, std::memory_order_relaxed);
        return true;
    }

    
    Price Trader::roundPricePassive(Price price, Side side, int digits)
    {
        double multiplier = std::pow(10.0, digits);
        
        if (side == Side::BUY)
        {
            // For BUY orders, round DOWN (passive bid is lower)
            return std::floor(price * multiplier) / multiplier;
        }
        else // SELL
        {
            // For SELL orders, round UP (passive ask is higher)
            return std::ceil(price * multiplier) / multiplier;
        }
    }

    bool Trader::placeLimitOrder(NanoTimestamp time, SymbolVenueIndex sbi, Side side, Quantity qty, Price price)
    {
        OrderID oid;
        m_uuidGenerator.generateBase62ToBuffer15(oid);
        const auto engineTime = m_engine.getClock().now();
        TradingOrder to{time, oid, 0, side, price, qty, OrderStatus::PendingNew, 0, 0, 0};
        const auto &ordSig = m_alloc.makeShared<OrderUpdateSignal>(engineTime, to);
        m_ordPub.publish(sbi, ordSig);
        return true;
    }
    
    bool Trader::cancelAllOrders(SymbolVenueIndex sbi, Side side)
    {
        NanoTimestamp time = Clock::nonBulletNow();
        const auto engineTime = m_engine.getClock().now();
        TradingOrder to{time, {}, 0, side, 0, 0, OrderStatus::PendingCancel, 0, 0, 0};
        const auto &ordSig = m_alloc.makeShared<OrderUpdateSignal>(engineTime, to);
        m_ordPub.publish(sbi, ordSig);
        return true;
    }


    bool Trader::getSymbolPair(const SymbolIndex& pair, SymbolIndex &baseSymbol, SymbolIndex &priceSymbol)
    {
        const auto& p = m_pairCache.find(pair);
        if (p)
        {
          const auto& d = p->second;
          baseSymbol = d.first;
          priceSymbol = d.second;
          return true;
        }  
        auto& symbol = m_symbolTable.getSymbol(pair);
        std::string_view sv(symbol.str);
        // Symbol base(sv.substr(sv.length() - 4, 4));
        // Symbol price(sv.substr(0, sv.length() - 4));
        baseSymbol = m_symbolTable.getSymbolIndex(sv.substr(sv.length() - 4, 4));
        priceSymbol = m_symbolTable.getSymbolIndex(sv.substr(0, sv.length() - 4));
        auto r = std::make_pair(baseSymbol, priceSymbol);
        m_pairCache.emplace(pair, r);
        return true;
    }

    bool Trader::evaluate(SymbolVenueIndex symbolVenueIndex)
    {
        const auto symIdx = m_symbolTable.toSymbolIndex(symbolVenueIndex);
        const bool allowed = symIdx.ok() && symIdx.get() < m_tradeSymbolAllowMask.size() && m_tradeSymbolAllowMask[symIdx.get()];
        if (!allowed)
            return true;

        // Throttle evaluations to at most once per 10 seconds per symbolVenueIndex.
        // This function can be triggered frequently by both book commits and position updates.
        {
            const auto idx = static_cast<std::size_t>(symbolVenueIndex);
            if (idx < m_lastEvalSteadyNs.size())
            {
                constexpr std::int64_t kIntervalNs = 1LL * 1000LL * 1000LL * 1000LL; // 10s
                const auto nowNs = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                      std::chrono::steady_clock::now().time_since_epoch())
                                      .count();

                auto &last = m_lastEvalSteadyNs[idx];
                std::int64_t prev = last.load(std::memory_order_relaxed);
                while (true)
                {
                    if (prev != 0 && (nowNs - prev) < kIntervalNs)
                        return true;
                    if (last.compare_exchange_weak(prev, nowNs, std::memory_order_relaxed))
                        break;
                    // prev updated; retry with latest value.
                }
            }
        }

        NanoTimestamp time = Clock::nonBulletNow();

        Price lastBid = m_lastBBO[0][symbolVenueIndex].price;
        Price lastAsk = m_lastBBO[1][symbolVenueIndex].price;

    //    std::cout << "Received BBO for symbolVenueIndex " << symbolVenueIndex
    //               << " Bid: " << tsig->bid.price << " Ask: " << tsig->ask.price << " Last Bid: " << lastBid << " Last Ask: " << lastAsk << std::endl;


        auto& symbol = m_symbolTable.getSymbol(symbolVenueIndex);
        double pos = 0.0;
        double entryPx = 0.0;

        const auto& posCache = getSigCache<PositionSignal>(m_inputPositionSigName);
        const auto& posConsolidatedSig = posCache ? posCache.getSignal(symbolVenueIndex, 0) : SharedSig<PositionSignal>{};
        if (posConsolidatedSig)
        {
            pos = posConsolidatedSig->positionQty;
            entryPx = posConsolidatedSig->entryPx;
        }
        const double buyPos = m_omg->getOpenPos(symbolVenueIndex, Side::BUY);
        const double sellPos = m_omg->getOpenPos(symbolVenueIndex, Side::SELL);
        const double volMult = m_volMult.load(std::memory_order_relaxed);
        const double volIntercept = m_volIntercept.load(std::memory_order_relaxed);
        const double positionLimit = m_positionLimit.load(std::memory_order_relaxed);
        const double btcUsdtMacdCoeff = m_btcUsdtMacdCoeff.load(std::memory_order_relaxed);
        const auto& emaCache = getSigCache<FloatSignal>(m_inputFairValueSigName);
        const auto& volCache = getSigCache<FloatSignal>(m_inputVolatilitySigName);
        const auto& btcUsdtMacdCache = getSigCache<FloatSignal>(m_inputBTCUSDTMACDSigName);
        const auto& rvb10Cache = getSigCache<FloatSignal>(m_inputRVB10SigName);
        const auto& rvs10Cache = getSigCache<FloatSignal>(m_inputRVS10SigName);
        const auto& bookImbCache = getSigCache<BookImbalanceSignal>(m_inputBookImbalanceSigName);

        if (emaCache && volCache)
        {
            const auto& emaSig = emaCache.getSignal(symbolVenueIndex, 0);
            const auto& volSig = volCache.getSignal(symbolVenueIndex, 0);

            // Optional: view RVB10/RVS10 EMA values (if present in caches).
            const auto& rvb10Sig = rvb10Cache ? rvb10Cache.getSignal(symbolVenueIndex, 0) : SharedSig<FloatSignal>{};
            const auto& rvs10Sig = rvs10Cache ? rvs10Cache.getSignal(symbolVenueIndex, 0) : SharedSig<FloatSignal>{};

            if (emaSig && volSig)
            {
                const auto now = Clock::nonBulletNow();
                double btcUsdtMacd = std::numeric_limits<double>::quiet_NaN();
                if (m_btcUsdtSymbolVenueIndex.ok() && btcUsdtMacdCache)
                {
                    const auto& btcUsdtMacdSig = btcUsdtMacdCache.getSignal(m_btcUsdtSymbolVenueIndex, 0);
                    if (btcUsdtMacdSig)
                        btcUsdtMacd = btcUsdtMacdSig->value;
                }

                double btcUsdtMacdAdj = 0.0;
                if (std::isfinite(btcUsdtMacd) && std::isfinite(btcUsdtMacdCoeff) && emaSig->value > 0.0)
                {
                    const double btcUsdtMacdReturn = btcUsdtMacd * 1.0e-4;
                    btcUsdtMacdAdj = emaSig->value * btcUsdtMacdCoeff * btcUsdtMacdReturn;
                }

                const double fairValueCenter = emaSig->value + btcUsdtMacdAdj;
                // VolatilitySignal is in return units (log-return sigma). Convert to price-width.
                // Use max(symbolVol, BTCUSDTVol) so volatility doesn't get understated.
                const double fairValue = std::abs(fairValueCenter);
                double returnVol = std::abs(volSig->value);
                if (m_btcUsdtSymbolVenueIndex.ok())
                {
                    const auto& btcVolSig = volCache.getSignal(m_btcUsdtSymbolVenueIndex, 0);
                    if (btcVolSig)
                        returnVol = std::max(returnVol, std::abs(btcVolSig->value));
                }
                const double pricingVol = std::max(0.0, returnVol * volMult + volIntercept);
                const double volAdj = fairValue * pricingVol;

                if (rvb10Sig && rvs10Sig)
                {
                    LOG4CXX_INFO(m_logger, "Trader view: sym=" << symbol.str << " pos=" << pos << " entryPx=" << entryPx
                        << " RVB10=" << rvb10Sig->value << " RVS10=" << rvs10Sig->value);
                }
                const double positionVolSlope = m_positionVolSlope.load(std::memory_order_relaxed);
                const double positionSkew = std::clamp( (pos/std::max(positionLimit,0.1) ) * positionVolSlope,
                    -m_positionVolMaxMult, m_positionVolMaxMult) * volAdj;
            
                Price buyPrice = fairValueCenter - volAdj - positionSkew;
                Price sellPrice = fairValueCenter + volAdj - positionSkew;

                // Passive logic moved out of placeLimitOrder():
                // 1) apply L2 book constraint
                // 2) round passively
                Price buyOrderPrice = buyPrice;
                Price sellOrderPrice = sellPrice;

                constexpr Price kTick = 0.01;

                bool hasAggBid = false;
                bool hasAggAsk = false;

                // L2 book constraint:
                // - Find the first "sizable" price level on each side with size > MIN_SIZE.
                // - Quote 1 tick more aggressive than that sizable level,
                //   but still 1 tick more passive than the top-of-book level.
                {
                    constexpr Size MIN_SIZE = 2000;
                    const Price tick = kTick;

                    const auto& books = m_engine.getPriceBooks();
                    const auto sbi = static_cast<std::size_t>(symbolVenueIndex);
                    if (sbi < books.size())
                    {
                        const auto& book = books[sbi];
                        book.lock_shared();

                        const auto bookTime = book.getExchTime();

                        Price topBidPx = Price::UNDEFINED;
                        Price sizableBidPx = Price::UNDEFINED;
                        const auto& bids = book.get(muse2::BookSide::BID);
                        if (bids.cbegin() != bids.cend())
                            topBidPx = bids.cbegin()->price;

                        for (auto it = bids.cbegin(); it != bids.cend(); ++it)
                        {
                            if (it->size > MIN_SIZE)
                            {
                                sizableBidPx = it->price;
                                hasAggBid = true;
                                break;
                            }
                        }

                        Price topAskPx = Price::UNDEFINED;
                        Price sizableAskPx = Price::UNDEFINED;
                        const auto& asks = book.get(muse2::BookSide::ASK);
                        if (asks.cbegin() != asks.cend())
                            topAskPx = asks.cbegin()->price;

                        for (auto it = asks.cbegin(); it != asks.cend(); ++it)
                        {
                            if (it->size > MIN_SIZE)
                            {
                                sizableAskPx = it->price;
                                hasAggAsk = true;
                                break;
                            }
                        }

                        book.unlock_shared();

                        if (bookTime.time_since_epoch().count() != 0)
                            time = bookTime;

                        if (hasAggBid && sizableBidPx.ok())
                        {
                            // 1 tick more aggressive than sizable bid
                            Price targetBid = sizableBidPx + tick;

                            // Still more passive than top-of-book bid
                            if (topBidPx.ok() && topBidPx > tick)
                                targetBid = std::min(targetBid, topBidPx - tick);

                            if (buyOrderPrice > targetBid)
                                buyOrderPrice = targetBid;
                        }

                        if (hasAggAsk && sizableAskPx.ok())
                        {
                            // 1 tick more aggressive than sizable ask
                            Price targetAsk = sizableAskPx - tick;

                            // Still more passive than top-of-book ask
                            if (topAskPx.ok())
                                targetAsk = std::max(targetAsk, topAskPx + tick);

                            if (sellOrderPrice < targetAsk)
                                sellOrderPrice = targetAsk;
                        }
                    }
                }

                // Exit-side passivity constraint vs. entry price:
                // - Long position exit is SELL: ensure ask is not below entry.
                // - Short position exit is BUY: ensure bid is not above entry.
                if (std::isfinite(entryPx) && entryPx > 0.0)
                {
                    if (pos > 0.0)
                    {
                        // Ensure we don't exit more aggressively than entry.
                        if (sellOrderPrice < entryPx + kTick)
                            sellOrderPrice = entryPx + kTick;
                    }
                    else if (pos < 0.0)
                    {
                        // Ensure we don't exit more aggressively than entry.
                        if (entryPx > kTick && buyOrderPrice > entryPx - kTick)
                            buyOrderPrice = entryPx - kTick;
                        else if (entryPx <= kTick && buyOrderPrice > entryPx)
                            buyOrderPrice = entryPx;
                    }
                }

                buyOrderPrice = roundPricePassive(buyOrderPrice, Side::BUY, 2);
                sellOrderPrice = roundPricePassive(sellOrderPrice, Side::SELL, 2);

                // Publish parameters snapshot for KDB.
                {
                    double bookImb = std::numeric_limits<double>::quiet_NaN();
                    double bookBidW = std::numeric_limits<double>::quiet_NaN();
                    double bookAskW = std::numeric_limits<double>::quiet_NaN();
                    double bookBestBidPx = std::numeric_limits<double>::quiet_NaN();
                    double bookBestAskPx = std::numeric_limits<double>::quiet_NaN();

                    if (bookImbCache)
                    {
                        const auto& bookImbSig = bookImbCache.getSignal(symbolVenueIndex, 0);
                        if (bookImbSig)
                        {
                            bookImb = bookImbSig->imbalance;
                            bookBidW = bookImbSig->bidWeightedSize;
                            bookAskW = bookImbSig->askWeightedSize;
                            bookBestBidPx = bookImbSig->bestBidPx;
                            bookBestAskPx = bookImbSig->bestAskPx;
                        }
                    }

                    auto paramsSig = m_alloc.makeShared<TraderParamsSignal>(time);
                    paramsSig->addParam(TraderParamKey("fairValueBase"), emaSig->value);
                    paramsSig->addParam(TraderParamKey("btcMacd"), btcUsdtMacd);
                    paramsSig->addParam(TraderParamKey("btcMacdCoeff"), btcUsdtMacdCoeff);
                    paramsSig->addParam(TraderParamKey("btcMacdAdj"), btcUsdtMacdAdj);
                    paramsSig->addParam(TraderParamKey("fairValue"), fairValue);
                    paramsSig->addParam(TraderParamKey("returnVol"), returnVol);
                    paramsSig->addParam(TraderParamKey("volMult"), volMult);
                    paramsSig->addParam(TraderParamKey("volIntercept"), volIntercept);
                    paramsSig->addParam(TraderParamKey("pricingVol"), pricingVol);
                    paramsSig->addParam(TraderParamKey("volAdj"), volAdj);
                    paramsSig->addParam(TraderParamKey("bookImb"), bookImb);
                    paramsSig->addParam(TraderParamKey("bookBidW"), bookBidW);
                    paramsSig->addParam(TraderParamKey("bookAskW"), bookAskW);
                    paramsSig->addParam(TraderParamKey("bookBestBidPx"), bookBestBidPx);
                    paramsSig->addParam(TraderParamKey("bookBestAskPx"), bookBestAskPx);
                    paramsSig->addParam(TraderParamKey("pos"), pos);
                    paramsSig->addParam(TraderParamKey("entryPx"), entryPx);
                    paramsSig->addParam(TraderParamKey("buyOpenPos"), buyPos);
                    paramsSig->addParam(TraderParamKey("sellOpenPos"), sellPos);
                    paramsSig->addParam(TraderParamKey("positionLimit"), positionLimit);
                    paramsSig->addParam(TraderParamKey("positionSkew"), positionSkew);
                    paramsSig->addParam(TraderParamKey("buyOrderPrice"), static_cast<double>(buyOrderPrice));
                    paramsSig->addParam(TraderParamKey("sellOrderPrice"), static_cast<double>(sellOrderPrice));
                    paramsSig->addParam(TraderParamKey("hasAggBid"), hasAggBid ? 1.0 : 0.0);
                    paramsSig->addParam(TraderParamKey("hasAggAsk"), hasAggAsk ? 1.0 : 0.0);
                    const bool tradingEnabled = m_tradingEnabled.load(std::memory_order_relaxed);
                    paramsSig->addParam(TraderParamKey("tradingEnabled"), tradingEnabled ? 1.0 : 0.0);
                    m_paramsPub.publish(symbolVenueIndex, paramsSig);
                }

                // Publish our computed quote (pre-passive adjustment) as MyBBO.
                const auto &myBboSig = m_alloc.makeShared<BBOSignal>(
                    now,
                    now,
                    PriceSize{buyOrderPrice, 1, 0},
                    PriceSize{sellOrderPrice, 1, 0});
                m_myBboPub.publish(symbolVenueIndex, myBboSig);

                // If the book has no quotes with size > MIN_SIZE, do not place/cancel orders.
                // Also skip per-side if that side has no qualifying quote.
                
                if (!hasAggBid && !hasAggAsk)
                    return true;

                
                // Track last *placed* prices (post-passive adjustment/rounding)
                m_lastBBO[0][symbolVenueIndex] = PriceSize{buyOrderPrice, 0, 0};
                m_lastBBO[1][symbolVenueIndex] = PriceSize{sellOrderPrice, 0, 0};

                const bool tradingEnabled = m_tradingEnabled.load(std::memory_order_relaxed);
                const double orderSize = static_cast<double>(m_orderSize);
                const bool canPlaceBuy = (pos + buyPos + orderSize) <= positionLimit;
                const bool canPlaceSell = (pos - sellPos - orderSize) >= -positionLimit;
            

                std::cout << "Open position on BUY is" << buyPos << std::endl;
                std::cout << "Open position on SELL is" << sellPos << std::endl;
                std::cout << "test1" << std::endl;
                std::cout << "check:"<< lastBid << "," << buyOrderPrice << "," << lastAsk << "," << sellOrderPrice << std::endl;
                std::cout << "hasAggBid:"<< hasAggBid << "," << "hasAggAsk:"<< hasAggAsk << std::endl;
                std::cout << "tradingEnabled:"<< tradingEnabled << std::endl;
                std::cout << "canPlaceBuy:" << canPlaceBuy << "," << "canPlaceSell:" << canPlaceSell << std::endl;

                if (hasAggBid && tradingEnabled && std::abs(lastBid - buyOrderPrice) > 0.01 && canPlaceBuy)
                {
                    cancelAllOrders(symbolVenueIndex, Side::BUY);
                    placeLimitOrder(time, symbolVenueIndex, Side::BUY, m_orderSize, buyOrderPrice);
                }
                else
                {
                    if (hasAggBid && tradingEnabled && buyPos == 0.0 && pos < 0.0 && canPlaceBuy)
                    {
                        placeLimitOrder(time, symbolVenueIndex, Side::BUY, m_orderSize, buyOrderPrice);
                    }
                }

                if (hasAggAsk && tradingEnabled && std::abs(lastAsk - sellOrderPrice) > 0.01 && canPlaceSell)
                {
                    cancelAllOrders(symbolVenueIndex, Side::SELL);
                    placeLimitOrder(time, symbolVenueIndex, Side::SELL, m_orderSize, sellOrderPrice);
                }
                else
                {
                    if (hasAggAsk && tradingEnabled && sellPos == 0.0 && pos > 0.0 && canPlaceSell)
                    {
                        placeLimitOrder(time, symbolVenueIndex, Side::SELL, m_orderSize, sellOrderPrice);
                    }
                }
            }
    
        }
        return true;
    }
    bool Trader::onPosition(const SigName &, SymbolVenueIndex symbolVenueIndex, const SharedSig<PositionSignal> &psig)
    {
        (void)psig;
        return evaluate(symbolVenueIndex);
    }

    bool Trader::onPriceBookCommit(
        const SigName &, SymbolVenueIndex symbolVenueIndex, const SharedSig<PriceBookCommitSignal> &sig)
    {
        (void)sig;
        return evaluate(symbolVenueIndex);
    }

    REGISTER_NODE_TYPE({}, "Trader", [](Engine &engine, const tinyxml2::XMLElement &config)
                       { return std::make_unique<Trader>(engine, config); });
}