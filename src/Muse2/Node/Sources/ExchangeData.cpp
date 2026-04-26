#include "ExchangeData.hpp"
#include <Muse2/Util/Misc.hpp>
#include <boost/utility/string_view.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace muse2::comp
{

    ExchangeData::ExchangeData(Engine &engine, const tinyxml2::XMLElement &config) : NodeBase(engine, config)
    {

        SigName outputSigName;
        SigName outputPBSigName;
        SigName outputBBOSigName;
        SigName outputExBBOSigName;
        SigName outputLiqSigName;
        SigName outputPBCommitSigName;
        SigName outputBookImbalanceSigName;

        XMLConfig::parseAttribute(config, "OutputTradeSig", outputSigName, SigName("Trade"));
        XMLConfig::parseAttribute(config, "OutputPriceBookSig", outputPBSigName, SigName("PBUpdate"));
        XMLConfig::parseAttribute(config, "OutputBBOSig", outputBBOSigName, SigName("BBO"));
        XMLConfig::parseAttribute(config, "OutputExchBBOSig", outputExBBOSigName, SigName("EXBBO"));
        XMLConfig::parseAttribute(config, "OutputLiquidationSig", outputLiqSigName, SigName("Liquidation"));
        XMLConfig::parseAttribute(config, "OutputPriceBookCommitSig", outputPBCommitSigName, SigName("Book"));
        XMLConfig::parseAttribute(config, "OutputBookImbalanceSig", outputBookImbalanceSigName, SigName("BookImbalance"));

        XMLConfig::parseAttribute(config, "IsFuture", m_isFuture, uint64_t(0));
        XMLConfig::parseAttribute(config, "Host", m_host, std::string("stream.binance.com"));
        XMLConfig::parseAttribute(config, "Port", m_port, std::string("9443"));

        XMLConfig::parseAttribute(config, "BookDecay", m_bookDecay, 10.0);
        if (!(m_bookDecay >= 0.0))
            m_bookDecay = 0.0;

        XMLConfig::parseAttribute(config, "BookImbalanceRecalcEvery", m_bookImbalanceRecalcEvery, uint32_t(1000));

        // Optional symbol lists.
        // - Symbols: applies to both trade + depth.
        // - TradeSymbols / DepthSymbols: override per-stream.
        std::string symbolsCsv;
        std::string tradeSymbolsCsv;
        std::string depthSymbolsCsv;
        std::string liquidationSymbolsCsv;
        uint64_t enableLiquidations = 0;
        uint64_t printLiquidations = 0;
        XMLConfig::parseAttribute(config, "Symbols", symbolsCsv, std::string(""));
        XMLConfig::parseAttribute(config, "TradeSymbols", tradeSymbolsCsv, std::string(""));
        XMLConfig::parseAttribute(config, "DepthSymbols", depthSymbolsCsv, std::string(""));
        XMLConfig::parseAttribute(config, "EnableLiquidations", enableLiquidations, uint64_t(0));
        XMLConfig::parseAttribute(config, "LiquidationSymbols", liquidationSymbolsCsv, std::string(""));
        XMLConfig::parseAttribute(config, "PrintLiquidations", printLiquidations, uint64_t(0));

        std::cout << "ExchangeData: configuring symbols..." << tradeSymbolsCsv << "|" << depthSymbolsCsv << std::endl;
        const auto defaultSymbols = muse2::util::parseSymbolList(symbolsCsv);
        m_tradeSymbols = muse2::util::parseSymbolList(tradeSymbolsCsv);
        m_depthSymbols = muse2::util::parseSymbolList(depthSymbolsCsv);
        m_enableLiquidations = (enableLiquidations != 0);
        m_printLiquidations = (printLiquidations != 0);
        m_liqSymbols = muse2::util::parseSymbolList(liquidationSymbolsCsv);
        if (m_tradeSymbols.empty())
            m_tradeSymbols = defaultSymbols;
        if (m_depthSymbols.empty())
            m_depthSymbols = defaultSymbols;
        if (m_enableLiquidations && m_liqSymbols.empty())
            m_liqSymbols = defaultSymbols;
        for (const auto &sym : m_tradeSymbols)
        {
            std::cout << "ExchangeData: subscribing to trades for symbol: " << sym << std::endl;
        }


        m_tradePub = registerSignal<AggTradeSignal>(outputSigName);
        m_pbPub = registerSignal<PriceBookUpdateSignal>(outputPBSigName);
        m_pbCommitPub = registerSignal<PriceBookCommitSignal>(outputPBCommitSigName);
        m_bookImbPub = registerSignal<BookImbalanceSignal>(outputBookImbalanceSigName);
        m_wsp = std::make_unique<binapi::ws::websockets>(m_ioctx, m_host, m_port);
        m_bboPub = registerSignal<BBOSignal>(outputBBOSigName);
        m_exchBboPub = registerSignal<BBOSignal>(outputExBBOSigName);
        m_liqPub = registerSignal<OrderUpdateSignal>(outputLiqSigName);

        const auto symbolVenueCapacity = m_symbolTable.getSymbolVenueCapacity();
        m_bookImbalanceCommitCount.assign(symbolVenueCapacity, 0);
        m_topAskPx.assign(symbolVenueCapacity, 0.0);
        m_topBidPx.assign(symbolVenueCapacity, 0.0);
        m_askWeightedSize.assign(symbolVenueCapacity, 0.0);
        m_bidWeightedSize.assign(symbolVenueCapacity, 0.0);
        m_askInit.assign(symbolVenueCapacity, 0);
        m_bidInit.assign(symbolVenueCapacity, 0);
    }

    bool ExchangeData::onMessage(const char *fl, int ec, std::string errmsg, const char *ptr, std::size_t size)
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

    void ExchangeData::startTx()
    {
        std::cout << "ExchangeData: starting subscriptions..." << std::endl;
        auto processQuote = [&](const char *fl, int ec, std::string errmsg, binapi::ws::diff_depths_t msg) -> bool
        {
            if (ec)
            {
                std::cout << "subscribe_quote(): fl=" << fl << ", ec=" << ec << ", errmsg: " << errmsg << ", msg: " << msg << std::endl;
                return false;
            }
            const auto sbi = m_symbolTable.getSymbolIndex(msg.s);
            auto &m_pb = m_engine.getPriceBookForWriting(sbi);
            // std::cout << "Quote update " << msg << std::endl;
            const auto time = muse2::Clock::TimePoint(muse2::Clock::duration(1000'000 * msg.E));
            const auto engineTime = m_engine.getClock().now();

            const bool modified = (!msg.a.empty() || !msg.b.empty());

            struct PriceBookCommitGuard
            {
                ::muse2::PriceBook& book;
                bool active{false};
                explicit PriceBookCommitGuard(::muse2::PriceBook& book) : book(book)
                {
                    book.lock();
                    active = true;
                }
                PriceBookCommitGuard(const PriceBookCommitGuard&) = delete;
                PriceBookCommitGuard& operator=(const PriceBookCommitGuard&) = delete;

                void unlockNow()
                {
                    if (active)
                    {
                        book.unlock();
                        active = false;
                    }
                }
                ~PriceBookCommitGuard()
                {
                    unlockNow();
                }
            } guard(m_pb);

            auto safeExp = [](double x) {
                // exp() overflows beyond ~709 for double; clamp keeps us finite.
                return std::exp(std::clamp(x, -700.0, 700.0));
            };

            auto safeLogRatio = [](double num, double den) {
                // Used for log-distance weighting; guard against non-positive values.
                if (!(num > 0.0) || !(den > 0.0))
                    return 0.0;
                return std::log(num / den);
            };

            auto bootstrapSide = [&](muse2::BookSide side) {
                if (side == muse2::BookSide::ASK)
                {
                    if (m_askInit[sbi] && std::isfinite(m_askWeightedSize[sbi]) && std::isfinite(m_topAskPx[sbi]))
                        return;
                    const auto& asks = m_pb.get(muse2::BookSide::ASK);
                    if (asks.empty())
                        return;
                    const double topAsk = static_cast<double>(asks.front().price);
                    double sum = 0.0;
                    for (auto it = asks.cbegin(); it != asks.cend(); ++it)
                    {
                        const double px = static_cast<double>(it->price);
                        const double sz = static_cast<double>(it->size);
                        // Use log(topAsk / px) so deeper levels have smaller weights.
                        const double logRatio = safeLogRatio(topAsk, px);
                        sum += sz * safeExp(m_bookDecay * logRatio);
                    }
                    m_topAskPx[sbi] = topAsk;
                    m_askWeightedSize[sbi] = sum;
                    m_askInit[sbi] = static_cast<uint8_t>(std::isfinite(sum) && std::isfinite(topAsk));
                }
                else
                {
                    if (m_bidInit[sbi] && std::isfinite(m_bidWeightedSize[sbi]) && std::isfinite(m_topBidPx[sbi]))
                        return;
                    const auto& bids = m_pb.get(muse2::BookSide::BID);
                    if (bids.empty())
                        return;
                    const double topBid = static_cast<double>(bids.front().price);
                    double sum = 0.0;
                    for (auto it = bids.cbegin(); it != bids.cend(); ++it)
                    {
                        const double px = static_cast<double>(it->price);
                        const double sz = static_cast<double>(it->size);
                        // Use log(px / topBid) so deeper levels have smaller weights.
                        const double logRatio = safeLogRatio(px, topBid);
                        sum += sz * safeExp(m_bookDecay * logRatio);
                    }
                    m_topBidPx[sbi] = topBid;
                    m_bidWeightedSize[sbi] = sum;
                    m_bidInit[sbi] = static_cast<uint8_t>(std::isfinite(sum) && std::isfinite(topBid));
                }
            };

            // Batch update: apply all book updates first, then adjust weighted sums once using final top-of-book.
            const auto& preAsks = m_pb.get(muse2::BookSide::ASK);
            const auto& preBids = m_pb.get(muse2::BookSide::BID);

            bool haveAskState = (m_askInit[sbi] != 0) && std::isfinite(m_askWeightedSize[sbi]) && std::isfinite(m_topAskPx[sbi]) && !preAsks.empty();
            bool haveBidState = (m_bidInit[sbi] != 0) && std::isfinite(m_bidWeightedSize[sbi]) && std::isfinite(m_topBidPx[sbi]) && !preBids.empty();

            double oldTopAsk = haveAskState ? m_topAskPx[sbi] : 0.0;
            double oldTopBid = haveBidState ? m_topBidPx[sbi] : 0.0;

            if (haveAskState)
            {
                const double bookTop = static_cast<double>(preAsks.front().price);
                if (bookTop != oldTopAsk)
                    haveAskState = false;
            }
            if (haveBidState)
            {
                const double bookTop = static_cast<double>(preBids.front().price);
                if (bookTop != oldTopBid)
                    haveBidState = false;
            }

            double askDeltaWeighted = 0.0;
            double bidDeltaWeighted = 0.0;

            for (const auto c : msg.a)
            {
                const auto &pbSig = m_alloc.makeShared<PriceBookUpdateSignal>(
                    engineTime,
                    time,
                    c.price.convert_to<double>(),
                    static_cast<muse2::Size>(100 * c.amount.real().convert_to<double>()),
                    1,
                    muse2::BookSide::ASK);
                m_pbPub.publish(sbi, pbSig);

                const auto px = c.price.convert_to<double>();
                const auto sz = static_cast<muse2::Size>(100 * c.amount.real().convert_to<double>());
                muse2::Size prevSize = 0;
                if (sz == 0)
                {
                    prevSize = std::get<1>(m_pb.removePriceLevel(muse2::BookSide::ASK, time, px));
                }
                else
                {
                    prevSize = std::get<2>(m_pb.setPriceLevel(muse2::BookSide::ASK, time, px, sz, 1));
                }

                if (haveAskState)
                {
                    const double logRatio = safeLogRatio(oldTopAsk, px);
                    askDeltaWeighted += (static_cast<double>(sz) - static_cast<double>(prevSize)) * safeExp(m_bookDecay * logRatio);
                }
            }
            for (const auto c : msg.b)
            {
                const auto &pbSig = m_alloc.makeShared<PriceBookUpdateSignal>(
                    engineTime,
                    time,
                    c.price.convert_to<double>(),
                    static_cast<muse2::Size>(100 * c.amount.real().convert_to<double>()),
                    1,
                    muse2::BookSide::BID);
                m_pbPub.publish(sbi, pbSig);
                const auto px = c.price.convert_to<double>();
                const auto sz = static_cast<muse2::Size>(100 * c.amount.real().convert_to<double>());
                muse2::Size prevSize = 0;
                if (sz == 0)
                {
                    prevSize = std::get<1>(m_pb.removePriceLevel(muse2::BookSide::BID, time, px));
                }
                else
                {
                    prevSize = std::get<2>(m_pb.setPriceLevel(muse2::BookSide::BID, time, px, sz, 1));
                }

                if (haveBidState)
                {
                    const double logRatio = safeLogRatio(px, oldTopBid);
                    bidDeltaWeighted += (static_cast<double>(sz) - static_cast<double>(prevSize)) * safeExp(m_bookDecay * logRatio);
                }
            }

            // Finalize weighted sums using the final new top-of-book after ALL updates.
            const auto& postAsks = m_pb.get(muse2::BookSide::ASK);
            const auto& postBids = m_pb.get(muse2::BookSide::BID);

            if (postAsks.empty())
            {
                m_askInit[sbi] = 0;
                m_topAskPx[sbi] = 0.0;
                m_askWeightedSize[sbi] = 0.0;
            }
            else if (haveAskState)
            {
                const double newTopAsk = static_cast<double>(postAsks.front().price);
                if (!(oldTopAsk > 0.0) || !(newTopAsk > 0.0))
                {
                    m_askInit[sbi] = 0;
                    m_topAskPx[sbi] = 0.0;
                    m_askWeightedSize[sbi] = 0.0;
                }
                else
                {
                    const double shift = safeLogRatio(newTopAsk, oldTopAsk);
                    m_askWeightedSize[sbi] = (m_askWeightedSize[sbi] + askDeltaWeighted) * safeExp(m_bookDecay * shift);
                    m_topAskPx[sbi] = newTopAsk;
                    if (!std::isfinite(m_askWeightedSize[sbi]) || m_askWeightedSize[sbi] < 0.0)
                    {
                        m_askInit[sbi] = 0;
                        m_topAskPx[sbi] = 0.0;
                        m_askWeightedSize[sbi] = 0.0;
                    }
                }
            }
            else
            {
                m_askInit[sbi] = 0;
                bootstrapSide(muse2::BookSide::ASK);
            }

            if (postBids.empty())
            {
                m_bidInit[sbi] = 0;
                m_topBidPx[sbi] = 0.0;
                m_bidWeightedSize[sbi] = 0.0;
            }
            else if (haveBidState)
            {
                const double newTopBid = static_cast<double>(postBids.front().price);
                if (!(oldTopBid > 0.0) || !(newTopBid > 0.0))
                {
                    m_bidInit[sbi] = 0;
                    m_topBidPx[sbi] = 0.0;
                    m_bidWeightedSize[sbi] = 0.0;
                }
                else
                {
                    const double shift = safeLogRatio(oldTopBid, newTopBid);
                    m_bidWeightedSize[sbi] = (m_bidWeightedSize[sbi] + bidDeltaWeighted) * safeExp(m_bookDecay * shift);
                    m_topBidPx[sbi] = newTopBid;
                    if (!std::isfinite(m_bidWeightedSize[sbi]) || m_bidWeightedSize[sbi] < 0.0)
                    {
                        m_bidInit[sbi] = 0;
                        m_topBidPx[sbi] = 0.0;
                        m_bidWeightedSize[sbi] = 0.0;
                    }
                }
            }
            else
            {
                m_bidInit[sbi] = 0;
                bootstrapSide(muse2::BookSide::BID);
            }

            
            // std::cout << std::endl;
            const auto& asks = m_pb.get(muse2::BookSide::ASK);
            const auto& bids = m_pb.get(muse2::BookSide::BID);
            auto a = asks.cbegin(), b = bids.cbegin();
            if ( a == asks.cend() || b == bids.cend() )
            {

            }
            else
            {
                const auto &bboSig = m_alloc.makeShared<BBOSignal>(time, time, PriceSize{b->price, b->size, 0}, PriceSize{a->price, a->size, 0});
                m_bboPub.publish(sbi, bboSig);
            }

            const auto seqNo = m_pb.getSeqNo();
            const auto topChangedLevel = m_pb.getTopChangedLevel();
            guard.unlockNow();

            if (modified)
            {
                const auto trackLevelsSeqNo = m_pb.getTrackLevelsSeqNo();
                const auto &commitSig = m_alloc.makeShared<PriceBookCommitSignal>(
                    time,
                    seqNo,
                    trackLevelsSeqNo,
                    topChangedLevel);
                m_pbCommitPub.publish(sbi, commitSig);

                // Periodically correct any drift by recomputing from the full book.
                // "Steps" here is the count of committed book updates per symbol.
                if (m_bookImbalanceRecalcEvery > 0)
                {
                    const auto newCount = ++m_bookImbalanceCommitCount[sbi];
                    if ((newCount % m_bookImbalanceRecalcEvery) == 0)
                    {
                        m_askInit[sbi] = 0;
                        m_bidInit[sbi] = 0;
                    }
                }

                // Ensure both sides are initialized before publishing. This avoids NaNs during startup when only one
                // side receives a first update, but the book already contains both sides.
                bootstrapSide(muse2::BookSide::ASK);
                bootstrapSide(muse2::BookSide::BID);

                if (m_askInit[sbi] && m_bidInit[sbi])
                {
                    const double askW = m_askWeightedSize[sbi];
                    const double bidW = m_bidWeightedSize[sbi];
                    const double denom = askW + bidW;
                    const double imb = (denom > 0.0) ? ((bidW - askW) / denom) : 0.0;
                    const double bestBidPx = m_topBidPx[sbi];
                    const double bestAskPx = m_topAskPx[sbi];
                    const auto &imbSig = m_alloc.makeShared<BookImbalanceSignal>(
                        time,
                        bidW,
                        askW,
                        std::clamp(imb, -1.0, 1.0),
                        bestBidPx,
                        bestAskPx);
                    m_bookImbPub.publish(sbi, imbSig);
                }
                else
                {
                    const double nan = std::numeric_limits<double>::quiet_NaN();
                    const auto &imbSig = m_alloc.makeShared<BookImbalanceSignal>(
                        time,
                        nan,
                        nan,
                        nan,
                        nan,
                        nan);
                    m_bookImbPub.publish(sbi, imbSig);
                }
            }

            // for (int i = 0; i < 10; i++)
            // {
            //     if(a == asks.cend() || b == bids.cend()) break;
            //     std::cout << a->price << ":" << a->size << "|" << b->price << ":" << b->size << std::endl;
            //     ++a;
            //     ++b;
            // }

            return true;
        };
        auto processTrade = [&](const char *fl, int ec, std::string errmsg, binapi::ws::agg_trade_t msg) -> bool
        {
            if (ec)
            {
                std::cout << "subscribe_trade(): fl=" << fl << ", ec=" << ec << ", errmsg: " << errmsg << ", msg: " << msg << std::endl;
                return false;
            }
            SymbolVenueIndex sbi;
            const auto now = Clock::nonBulletNow();
            const auto engineTime = m_engine.getClock().now();
            AggTrade td;
            //     std::cout << msg.q << std::endl;
            //     td.size = boost::lexical_cast<uint32_t>(msg.q);
            td.price = msg.p;
            td.exchTime = muse2::Clock::TimePoint(muse2::Clock::duration(1000'000 * msg.E));
            td.size = msg.q.convert_to<double>();
            td.takerBuyVolume = msg.m ? 1.0 : 0.0;
            td.tradeId = 0;
            td.buyerId = 0;
            td.sellerId = 0;
            td.isFuture = m_isFuture;
            sbi = m_symbolTable.getSymbolIndex(msg.s);
            const auto &tradeSig = m_alloc.makeShared<AggTradeSignal>(engineTime, td);
            m_tradePub.publish(sbi, tradeSig);
            return true;
        };

        auto processLiquidation = [&](const char *fl, int ec, std::string errmsg, binapi::ws::force_order_t msg) -> bool
        {
            if (ec)
            {
                std::cout << "forceOrder(): fl=" << fl << ", ec=" << ec << ", errmsg: " << errmsg << std::endl;
                return false;
            }

            const std::string &sym = msg.o.s;
            const uint64_t eventTimeMs = msg.E ? static_cast<uint64_t>(msg.E) : static_cast<uint64_t>(msg.o.T);
            const auto exchTime = muse2::Clock::TimePoint(muse2::Clock::duration(1000'000 * eventTimeMs));

            const auto now = Clock::nonBulletNow();
            const std::string &sideStrIn = msg.o.S;
            muse2::Side side = muse2::Side::UNKNOWN;
            if (sideStrIn == "BUY")
                side = muse2::Side::BUY;
            else if (sideStrIn == "SELL")
                side = muse2::Side::SELL;

            muse2::OrderStatus status = muse2::OrderStatus::Unknown;
            if (!msg.o.X.empty())
            {
                const auto &st = msg.o.X;
                if (st == "PENDING_NEW")
                    status = muse2::OrderStatus::PendingNew;
                else if (st == "NEW")
                    status = muse2::OrderStatus::New;
                else if (st == "PARTIALLY_FILLED")
                    status = muse2::OrderStatus::PartialFilled;
                else if (st == "FILLED")
                    status = muse2::OrderStatus::Filled;
                else if (st == "PENDING_CANCEL")
                    status = muse2::OrderStatus::PendingCancel;
                else if (st == "REJECTED")
                    status = muse2::OrderStatus::Rejected;
                else if (st == "EXPIRED")
                    status = muse2::OrderStatus::Expired;
                else if (st == "CANCELED")
                    status = muse2::OrderStatus::Canceled;
            }

            const double qty = msg.o.q.convert_to<double>();
            const double lastQty = msg.o.l.convert_to<double>();
            double cumQty = msg.o.z.convert_to<double>();
            if (cumQty == 0.0)
                cumQty = qty;

            double px = msg.o.ap.convert_to<double>();
            if (px == 0.0)
                px = msg.o.p.convert_to<double>();

            muse2::TradingOrder to{};
            to.exchTime = exchTime;
            to.exchOid = static_cast<uint64_t>(msg.o.i);
            to.side = side;
            to.price = px;
            to.quantity = qty;
            to.orderStatus = status;
            to.lastPx = px;
            to.lastQty = lastQty;
            to.cumQty = cumQty;
            to.isFuture = m_isFuture;

            if (m_printLiquidations)
            {
                const char *sideStr = (side == muse2::Side::BUY) ? "BUY" : (side == muse2::Side::SELL) ? "SELL" : "UNKNOWN";
                std::cout << "LIQ forceOrder sym=" << sym << " side=" << sideStr << " px=" << px << " qty=" << qty
                          << " lastQty=" << lastQty << " cumQty=" << cumQty << " timeMs=" << eventTimeMs << std::endl;
            }

            const auto sbi = m_symbolTable.getSymbolIndex(sym);
            const auto &sig = m_alloc.makeShared<OrderUpdateSignal>(now, to);
            m_liqPub.publish(sbi, sig);

            return true;
        };

        // Subscribe only to configured symbols.
        if (m_tradeSymbols.empty())
        {
            std::cout << "ExchangeData: no TradeSymbols configured; skipping agg_trade subscriptions" << std::endl;
        }
        else
        {
            std::cout << "ExchangeData: subscribing to trades..." << std::endl;
            for (const auto &sym : m_tradeSymbols)
                m_wsp->agg_trade(sym.c_str(), processTrade);
        }

        if (m_depthSymbols.empty())
        {
            std::cout << "ExchangeData: no DepthSymbols configured; skipping diff_depth subscriptions" << std::endl;
        }
        else
        {
            std::cout << "ExchangeData: subscribing to diff_depth..." << std::endl;
            for (const auto &sym : m_depthSymbols)
                m_wsp->diff_depth(sym.c_str(), binapi::e_freq::_100ms, processQuote);
        }

        if (!m_enableLiquidations)
        {
            std::cout << "ExchangeData: liquidations disabled; skipping forceOrder subscriptions" << std::endl;
        }
        else if (m_liqSymbols.empty())
        {
            std::cout << "ExchangeData: no LiquidationSymbols configured; skipping forceOrder subscriptions" << std::endl;
        }
        else
        {
            std::cout << "ExchangeData: subscribing to liquidations (forceOrder)..." << std::endl;
            for (const auto &sym : m_liqSymbols)
            {
                m_wsp->force_order(sym.c_str(), processLiquidation);
            }
        }

        // m_wsp->diff_depth("BNBUSDT", binapi::e_freq::_100ms, processQuote);

        m_hbThread = std::thread([&]()
                                 { m_ioctx.run(); });
    }

    void ExchangeData::stopTx()
    {
        m_wsp->unsubscribe_all();
        if (m_hbThread.joinable())
        {
            m_hbThread.join();
        }
    }
    REGISTER_NODE_TYPE({}, "ExchangeData", [](Engine &engine, const tinyxml2::XMLElement &config)
                       { return std::make_unique<ExchangeData>(engine, config); });
}