#include "PriceBookUpdateSignal.hpp"

#include <Muse2/Common/MarketDataIO.hpp>
#include <Muse2/Common/KdbTraits.hpp>

#include <Muse2/Common/Registry.hpp>
#include <Muse2/Util/Misc.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_SIGNAL_TYPE(PriceBookUpdateSignal);

  //------------------------------------------------------------------------------------------------------------------//

  void PriceBookUpdateSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    auto& s = reinterpret_cast<const PriceBookUpdateSignal&>(sig);

    // if (s.isSnapshot)
    //   os << "SNAPSHOT ";
    // os << '[';

    // for (uint32_t i = 0; i < s.updateCount; ++i)
    // {
    //   if (i)
    //     os << ", ";

      os << NanoTimestamp(Clock::Duration(s.update.exchTime)) << ' ' << s.update.bookSide << '/'
         << Price(s.update.price) << '/' << s.update.size << '/' << s.update.orderCount;
    // }

    // os << ']';
  }

  //------------------------------------------------------------------------------------------------------------------//

  void PriceBookUpdateSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    auto& s = reinterpret_cast<const PriceBookUpdateSignal&>(sig);

    // os << (s.isSnapshot ? "S": "I") << ',' << s.updateCount;

    // for (uint32_t i = 0; i < s.updateCount; ++i)
    // {
      os << ',' << NanoTimestamp(NanoDuration(s.update.exchTime)) << ',' << s.update.bookSide << ','
         << Price(s.update.price) << ',' << s.update.size << ',' << s.update.orderCount;
    // }
  }

  namespace
  {
    void defineKdbSchema(kdbtraits::SchemaBuilder& builder)
    {
      builder.addTimestamp("ExchangeTime", true)
          .addInt("Side")
          .addFloat("Price")
          .addFloat("Size")
          .addInt("OrderCount");
    }

    bool writeSignal(kdbtraits::Buffer& buffer, const SigHeader& sig)
    {
      const auto& signal = reinterpret_cast<const PriceBookUpdateSignal&>(sig);
      buffer.addTimestamp(signal.update.exchTime)
          .addInt(util::toUnderlying(signal.update.bookSide))
          .addFloat(signal.update.price)
          .addFloat(signal.update.size)
          .addInt(signal.update.orderCount);
      return true;
    }

    REGISTER_KDB_TRAITS(PriceBookUpdateSignal, defineKdbSchema, writeSignal);
  }
}

  //------------------------------------------------------------------------------------------------------------------//
