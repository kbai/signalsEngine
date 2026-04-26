
#include "PriceBookUpdator.hpp"
#include <Muse2/Common/MarketDataIO.hpp>
#include <Muse2/Common/Registry.hpp>

#include <cmath>

#include <limits>


namespace muse2::comp
{
    PriceBookUpdator::PriceBookUpdator(Engine &engine, const tinyxml2::XMLElement &config):
    NodeBase(engine,config),
    m_topLevels(2,std::vector<Price>(m_symbolTable.getSymbolCapacity(),0)),
    m_topSizes(2,std::vector<double>(m_symbolTable.getSymbolCapacity(),0))
    {
        XMLConfig::parseAttribute(config, "Input", m_input, SigName("PriceBooUpdate"));
        XMLConfig::parseAttribute(config, "WeightDecayTable",m_tableSpec);
        m_decayWeightTable = m_engine.getIndexedTable<SymbolTraits>(m_tableSpec.tableName).template getColumnHandle<double>(m_tableSpec);
        subscribe<PriceBookUpdateSignal>(m_input, MEMBER_SIGNAL_CB(onSignal));
    }

    bool PriceBookUpdator::onSignal(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SharedSig<PriceBookUpdateSignal>& sigPtr)
    {
        const PriceBookUpdateSignal* pbu = sigPtr.get();

        Size size = pbu->update.size;
        
        Price price = pbu->update.price;

        BookSide bookSide = pbu->update.bookSide;

        muse2::NanoTimestamp ts = pbu->h.time;

        double bookDecay = m_decayWeightTable[symbolVenueIndex];
        if(!std::isfinite(bookDecay) || bookDecay <= 0.0)
        {
            bookDecay = 10.0;
        }

        constexpr double MAX_EXP_ARG = 700.0;
        const auto safeExp = [](double x) -> double {
            if(!std::isfinite(x))
            {
                return 0.0;
            }
            if(x < -MAX_EXP_ARG)
            {
                return 0.0;
            }
            if(x > MAX_EXP_ARG)
            {
                x = MAX_EXP_ARG;
            }
            return std::exp(x);
        };
        const auto bidWeight = [&](double px, double topBid) -> double {
            if(px <= 0.0 || topBid <= 0.0)
            {
                return 0.0;
            }
            return safeExp(bookDecay * std::log(px / topBid));
        };
        const auto askWeight = [&](double px, double topAsk) -> double {
            if(px <= 0.0 || topAsk <= 0.0)
            {
                return 0.0;
            }
            return safeExp(-bookDecay * std::log(px / topAsk));
        };

        auto &m_pb = m_engine.getPriceBookForWriting(symbolVenueIndex);


        muse2::NanoTimestamp lastUpdateTime = m_pb.getExchTime();
        
        if(ts > lastUpdateTime || true){

            const auto& asks = m_pb.get(muse2::BookSide::ASK);
            const auto& bids = m_pb.get(muse2::BookSide::BID);


            //  std::cout << "bestBid:" << m_topLevels[muse2::util::toUnderlying(BookSide::BID)][symbolVenueIndex] <<"/" << m_topSizes[muse2::util::toUnderlying(BookSide::BID)][symbolVenueIndex] <<
            //  "/bestAsk:" << m_topLevels[muse2::util::toUnderlying(BookSide::ASK)][symbolVenueIndex] <<"/" << m_topSizes[muse2::util::toUnderlying(BookSide::ASK)][symbolVenueIndex] << std::endl;

            auto a = asks.cbegin(), b = bids.cbegin();
            if(a != asks.cend() && b != bids.cend()){
            double askSize = 0, bidSize = 0;
            double topAsk = a->price;
            double topBid = b->price;
            
            while(a != asks.cend()){
                askSize += 1.0 * (a->size) * askWeight(static_cast<double>(a->price), static_cast<double>(topAsk));
                ++a;
            }

            while(b != bids.cend()){
                bidSize += 1.0 * (b->size) * bidWeight(static_cast<double>(b->price), static_cast<double>(topBid));
                ++b;
            }

            // std::cout << "BookSnapshot:" << topAsk << ":" << askSize <<"/" << topBid << ":" << bidSize << "versus" <<
            //  m_topSizes[muse2::util::toUnderlying(muse2::BookSide::ASK)][symbolVenueIndex]  << ":" << m_topSizes[muse2::util::toUnderlying(muse2::BookSide::BID)][symbolVenueIndex] 
            //  <<std::endl;

            assert(1.0 > abs(m_topSizes[muse2::util::toUnderlying(muse2::BookSide::ASK)][symbolVenueIndex] - askSize));
            assert(1.0 > abs(m_topSizes[muse2::util::toUnderlying(muse2::BookSide::BID)][symbolVenueIndex] - bidSize));



            if(!(a == asks.cend() || b == bids.cend()))
            {
                // std::cout <<"[10LevelsOrderBook], " << lastUpdateTime.time_since_epoch().count() <<"," << lastUpdateTime << ",";
            for (int i = 0; i < 10; i++)
            {
                if(a == asks.cend()){
                    // std::cout << 0 << "," << 0 << ",";
                }else{
                // std::cout << a->price <<"," << a->size << ",";
                }
                if( a != asks.cend()){
                    ++a;
                }
                // if(a == asks.cend() || b == bids.cend()) break;
                // std::cout << a->price << ":" << a->size << "|" << b->price << ":" << b->size << std::endl;
                // ++a;
                // ++b;
            }
            for (int i = 0; i < 10; i++)
            {
                if(b == bids.cend()){
                    // std::cout << 0 << "," << 0 << ",";
                }else{
                // std::cout << b->price <<"," << b->size << ",";
                }

                if( b != bids.cend()){
                    ++b;
                }
                // if(a == asks.cend() || b == bids.cend()) break;
                // std::cout << a->price << ":" << a->size << "|" << b->price << ":" << b->size << std::endl;
                // ++a;
                // ++b;
            }
            // std::cout << std::endl;
            }
            }



        }

      

         std::vector<Price> priceLevelToRemove;
         priceLevelToRemove.reserve(100);
         if(bookSide == BookSide::ASK){
            const auto& bids = m_pb.get(muse2::BookSide::BID);
            Price& topPrice = m_topLevels[muse2::util::toUnderlying(muse2::BookSide::BID)][symbolVenueIndex];
            double& topSize = m_topSizes[muse2::util::toUnderlying(muse2::BookSide::BID)][symbolVenueIndex];
            auto b = bids.cbegin();

            while( b != bids.cend() && b->price >= price){
                 priceLevelToRemove.push_back(b->price);
                
                ++b;
            }
            for(const auto&p:priceLevelToRemove){
             const auto res = m_pb.removePriceLevel(BookSide::BID, ts, p);
                 topSize += (-static_cast<double>(std::get<1>(res))) * bidWeight(static_cast<double>(p), static_cast<double>(topPrice));
            }
            const Price& newTop = m_pb.get(muse2::BookSide::BID).front().price;
            if(static_cast<double>(topPrice) > 0.0 && static_cast<double>(newTop) > 0.0)
            {
                topSize *= safeExp(bookDecay * std::log(static_cast<double>(topPrice) / static_cast<double>(newTop)));
            }
            topPrice = newTop;
         }
         else{
            const auto& asks = m_pb.get(muse2::BookSide::ASK);
            Price& topPrice = m_topLevels[muse2::util::toUnderlying(muse2::BookSide::ASK)][symbolVenueIndex];
            double& topSize = m_topSizes[muse2::util::toUnderlying(muse2::BookSide::ASK)][symbolVenueIndex];
            auto a = asks.cbegin();
            while( a != asks.cend() && a->price <= price){
                priceLevelToRemove.push_back(a->price);
              
                ++a;
            }
            for(const auto&p:priceLevelToRemove){
                 const auto res = m_pb.removePriceLevel(BookSide::ASK, ts, p);
                 std::cout << "Askchangedremoved" << std::get<1>(res) << " @ " <<p << std::endl;
                  topSize += (-static_cast<double>(std::get<1>(res))) * askWeight(static_cast<double>(p), static_cast<double>(topPrice));
            }
            const Price& newTop = m_pb.get(muse2::BookSide::ASK).front().price;
              if(static_cast<double>(topPrice) > 0.0 && static_cast<double>(newTop) > 0.0)
              {
                 topSize *= safeExp(bookDecay * std::log(static_cast<double>(newTop) / static_cast<double>(topPrice)));
              }
            topPrice = newTop;


         }
         std::cout << "===="<< lastUpdateTime <<  std::endl;
        
        Price& topPrice = m_topLevels[muse2::util::toUnderlying(bookSide)][symbolVenueIndex];

        double& topSize = m_topSizes[muse2::util::toUnderlying(bookSide)][symbolVenueIndex];



        
        Size prevSize;

        if(size == 0){
            prevSize = std::get<1>(m_pb.removePriceLevel(bookSide, ts, price));
        }else{
            prevSize = std::get<2>(m_pb.setPriceLevel(bookSide, ts, price,size, 1));
        }
        
        double sideSign = bookSide == BookSide::BID? 1.0:-1.0;




        const Price& latestTop = m_pb.get(bookSide).front().price;


        std::cout <<bookDecay << "/" << price <<"/" << size <<"/" << prevSize << "/" << topSize << "/"<< topPrice <<"/" << latestTop << "/" << bookSide << std::endl;

        if(topSize >= 1e-6 && topPrice != latestTop)
        {
            const double oldTopD = static_cast<double>(topPrice);
            const double newTopD = static_cast<double>(latestTop);
            if(oldTopD > 0.0 && newTopD > 0.0)
            {
                if(bookSide == BookSide::BID)
                {
                    topSize *= safeExp(bookDecay * std::log(oldTopD / newTopD));
                }
                else
                {
                    topSize *= safeExp(bookDecay * std::log(newTopD / oldTopD));
                }
            }
            std::cout  << "top "<<bookSide << "changed from" <<  topPrice <<" to " << latestTop <<  "topSize = " << topSize << std::endl;
        }

        topPrice = latestTop;

        const double weight = (bookSide == BookSide::BID)
                                  ? bidWeight(static_cast<double>(price), static_cast<double>(topPrice))
                                  : askWeight(static_cast<double>(price), static_cast<double>(topPrice));
        topSize += (static_cast<double>(size) - static_cast<double>(prevSize)) * weight;
        assert(topSize > 0);
        assert(topSize < 100000000);
        

        int a;
        // std::cin >> a;
        return true;

    }
        REGISTER_NODE_TYPE({}, "PriceBookUpdator", [](Engine &engine, const tinyxml2::XMLElement &config)
                       { return std::make_unique<PriceBookUpdator>(engine, config); });
}