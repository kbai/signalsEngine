#pragma once

#include <Muse2/Common/MarketData.hpp>
#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  //-----------------------------------------------------------------------------------------------------------------//

  struct FloatWithBBOSignal : public ScalarSignal<FloatWithBBOSignal>
  {
    static constexpr SigType TYPE = "FloatWithBBO";
    static constexpr SigVersion VERSION = 0;
    static const SigTypeID TYPE_ID;
    inline static const SigCSVHeadersList CSV_HEADERS
        = {"Value", "Exch Time", "Bid Px", "Bid Size", "Bid Order Count", "Ask Px", "Ask Size", "Ask Order Count"};

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    using ValueType = double;

    explicit FloatWithBBOSignal(NanoTimestamp time = {}) : h(TYPE_ID, time, sizeof(FloatWithBBOSignal)) {}

    FloatWithBBOSignal(
        NanoTimestamp time, ValueType value, NanoTimestamp exchTime, const PriceSize& bid, const PriceSize& ask)
      : h(TYPE_ID, time, sizeof(FloatWithBBOSignal)), value(value), exchTime(exchTime), bid(bid), ask(ask)
    {}

    SigHeader h;
    ValueType value;
    NanoTimestamp exchTime;
    PriceSize bid;
    PriceSize ask;
  };

  static_assert(IsSignal_v<FloatWithBBOSignal>);
  static_assert(std::is_standard_layout_v<FloatWithBBOSignal> && std::is_trivially_copyable_v<FloatWithBBOSignal>);

  //-----------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
