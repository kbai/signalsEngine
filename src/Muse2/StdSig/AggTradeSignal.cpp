#include "AggTradeSignal.hpp"

#include <Muse2/Common/MarketDataIO.hpp>
#include <Muse2/Common/KdbTraits.hpp>

#include <Muse2/Common/Registry.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_SIGNAL_TYPE(AggTradeSignal);

  //------------------------------------------------------------------------------------------------------------------//

  void AggTradeSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const AggTradeSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    os << s.aggTrade;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void AggTradeSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const AggTradeSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)

    os << s.aggTrade.exchTime << ',' << s.aggTrade.price << ',' << s.aggTrade.size << ',' << s.aggTrade.tradeId << ','
       << s.aggTrade.takerBuyVolume <<',' << s.aggTrade.tradeId << "," << s.aggTrade.buyerId << "," << s.aggTrade.sellerId << ","
       << s.aggTrade.isFuture;
  }

  namespace
  {
    void defineKdbSchema(kdbtraits::SchemaBuilder& builder)
    {
      builder.addFloat("Price").addFloat("Size").addInt("takerBuyVolume").addInt("IsFuture");
    }

    // {builder.addTimestamp("ExchangeTime",true).addFloat("Price").addFloat("Size").addFloat("TakerBuyVolume").addLong("TradeId").addLong("BuyerId").addLong("SellerId").addLong("IsFuture");}
    bool writeSignal(kdbtraits::Buffer& buffer, const SigHeader& sig)
    {
      const auto& signal = reinterpret_cast<const AggTradeSignal&>(sig);
      buffer.addFloat(signal.aggTrade.price).addFloat(signal.aggTrade.size)
          .addInt(signal.aggTrade.takerBuyVolume)
          .addInt(signal.aggTrade.isFuture);
      return true;
    }

    REGISTER_KDB_TRAITS(AggTradeSignal, defineKdbSchema, writeSignal);
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
