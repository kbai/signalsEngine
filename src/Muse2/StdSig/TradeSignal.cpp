#include "TradeSignal.hpp"

#include <Muse2/Common/MarketDataIO.hpp>
#include <Muse2/Common/KdbTraits.hpp>

#include <Muse2/Common/Registry.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_SIGNAL_TYPE(TradeSignal);

  //------------------------------------------------------------------------------------------------------------------//

  void TradeSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const TradeSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    os << s.trade;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void TradeSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const TradeSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)

    os << s.trade.exchTime << ',' << s.trade.price << ',' << s.trade.size << ',' << s.trade.tradeId << ','
       << s.trade.side << ',' << s.trade.qual[0] << ',' << s.trade.qual[1] << ',' << s.trade.qual[2] << ','
       << s.trade.qual[3];
  }

  namespace
  {
    void defineKdbSchema(kdbtraits::SchemaBuilder& builder)
    {
      builder.addTimestamp("ExchangeTime", true).addFloat("Price").addFloat("Size").addInt("TradeId");
    }

    bool writeSignal(kdbtraits::Buffer& buffer, const SigHeader& sig)
    {
      const auto& signal = reinterpret_cast<const TradeSignal&>(sig);
      buffer.addTimestamp(signal.trade.exchTime).addFloat(signal.trade.price).addFloat(signal.trade.size).addInt(0);
      return true;
    }

    REGISTER_KDB_TRAITS(TradeSignal, defineKdbSchema, writeSignal);
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
