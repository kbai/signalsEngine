#include "BBOSignal.hpp"

#include <Muse2/Common/MarketDataIO.hpp>
#include <Muse2/Common/KdbTraits.hpp>

#include <Muse2/Common/Registry.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_SIGNAL_TYPE(BBOSignal);

  //------------------------------------------------------------------------------------------------------------------//

  void BBOSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const BBOSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    os << s.exchTime << ',' << s.bid.price << ',' << s.bid.size << ',' << s.bid.orderCount << ','
       << s.ask.price << ',' << s.ask.size << ',' << s.ask.orderCount;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void BBOSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const BBOSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)

    os << s.exchTime << ',' << s.bid.price << ',' << s.bid.size << ',' << s.bid.orderCount << ','
       << s.ask.price << ',' << s.ask.size << ',' << s.ask.orderCount;
  }

  namespace
  {
    void defineKdbSchema(kdbtraits::SchemaBuilder& builder)
    {
      (void)builder;
      /*builder.addTimestamp("ExchangeTime",true).addFloat("Price").addFloat("Size").addInt("TradeId");*/
    }

    bool writeSignal(kdbtraits::Buffer& buffer, const SigHeader& sig)
    {
      (void)buffer;
      (void)sig;
      return true;
    }

    REGISTER_KDB_TRAITS(BBOSignal, defineKdbSchema, writeSignal);
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
