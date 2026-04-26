#pragma once

#include <Muse2/Common/MarketData.hpp>
#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  struct AggTradeSignal : public ScalarSignal<AggTradeSignal>
  {
    static constexpr SigType TYPE = "AggTrade";
    // static constexpr SigVersion VERSION = 0;
    static const SigTypeID TYPE_ID;
    // inline static const SigCSVHeadersList CSV_HEADERS
    //     = {"Exch Time", "Px", "Size", "ID", "Side", "Qual 1", "Qual 2", "Qual 3", "Qual 4"};
    static std::vector<std::string> getCsvHeaders(const SigDims& sigDims){return {"Exch Time", "Px", "Size","ID", "Side","TakerBuyVolume","BuyerId","SellerId"};};

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    explicit AggTradeSignal(NanoTimestamp time = {}) : h(TYPE_ID, time, sizeof(AggTradeSignal)) {}
    AggTradeSignal(NanoTimestamp time, const AggTrade& aggTrade) : h(TYPE_ID, time, sizeof(AggTradeSignal)), aggTrade(aggTrade) {}

    SigHeader h;
    AggTrade aggTrade;
  };

  static_assert(IsSignal_v<AggTradeSignal>);
  static_assert(std::is_standard_layout_v<AggTradeSignal> && std::is_trivially_copyable_v<AggTradeSignal>);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
