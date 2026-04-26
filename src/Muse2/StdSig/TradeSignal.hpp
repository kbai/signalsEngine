#pragma once

#include <Muse2/Common/MarketData.hpp>
#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  struct TradeSignal : public ScalarSignal<TradeSignal>
  {
    static constexpr SigType TYPE = "Trade";
    // static constexpr SigVersion VERSION = 0;
    static const SigTypeID TYPE_ID;
    // inline static const SigCSVHeadersList CSV_HEADERS
    //     = {"Exch Time", "Px", "Size", "ID", "Side", "Qual 1", "Qual 2", "Qual 3", "Qual 4"};
    static std::vector<std::string> getCsvHeaders(const SigDims& sigDims){return {"Exch Time", "Px", "Size", "ID", "Side", "Qual 1", "Qual 2", "Qual 3", "Qual 4"};};

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    explicit TradeSignal(NanoTimestamp time = {}) : h(TYPE_ID, time, sizeof(TradeSignal)) {}
    TradeSignal(NanoTimestamp time, const Trade& trade) : h(TYPE_ID, time, sizeof(TradeSignal)), trade(trade) {}

    SigHeader h;
    Trade trade;
  };

  static_assert(IsSignal_v<TradeSignal>);
  static_assert(std::is_standard_layout_v<TradeSignal> && std::is_trivially_copyable_v<TradeSignal>);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
