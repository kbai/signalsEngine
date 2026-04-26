#pragma once

#include <Muse2/Common/MarketData.hpp>
#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  struct BBOSignal : public ScalarSignal<BBOSignal>
  {
    static constexpr SigType TYPE = "BBO";
    // static constexpr SigVersion VERSION = 0;
    static const SigTypeID TYPE_ID;
    static std::vector<std::string> getCsvHeaders(const SigDims& sigDims){return  {"Exch Time", "Bid Px", "Bid Size", "Bid Order Count", "Ask Px", "Ask Size", "Ask Order Count"};};

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    explicit BBOSignal(NanoTimestamp time = {}) : h(TYPE_ID, time, sizeof(BBOSignal)) {}

    BBOSignal(NanoTimestamp time, NanoTimestamp exchTime, const PriceSize& bid, const PriceSize& ask)
      : h(TYPE_ID, time, sizeof(BBOSignal)), exchTime(exchTime), bid(bid), ask(ask)
    {}

    SigHeader h;
    NanoTimestamp exchTime;
    PriceSize bid;
    PriceSize ask;
  };

  static_assert(IsSignal_v<BBOSignal>);
  static_assert(std::is_standard_layout_v<BBOSignal> && std::is_trivially_copyable_v<BBOSignal>);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
