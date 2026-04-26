#pragma once

#include <Muse2/Common/MarketData.hpp>
#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//
  struct OrderUpdateSignal : public ScalarSignal<OrderUpdateSignal>
  {
    static constexpr SigType TYPE = "OrderUpdateSignal";
    // static constexpr SigVersion VERSION = 0;
    static const SigTypeID TYPE_ID;
    // inline static const SigCSVHeadersList CSV_HEADERS
    //     = {"Exch Time", "Px", "Size", "ID", "Side", "Qual 1", "Qual 2", "Qual 3", "Qual 4"};
    static std::vector<std::string> getCsvHeaders(const SigDims& sigDims){return {"Exch Time", "Px", "Size"};};

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    explicit OrderUpdateSignal(NanoTimestamp time = {}) : h(TYPE_ID, time, sizeof(OrderUpdateSignal)) {}
    OrderUpdateSignal(NanoTimestamp time, const TradingOrder& order) : h(TYPE_ID, time, sizeof(OrderUpdateSignal)), order(order) {}

    SigHeader h;
    TradingOrder order;
  };

  static_assert(IsSignal_v<OrderUpdateSignal>);
  static_assert(std::is_standard_layout_v<OrderUpdateSignal> && std::is_trivially_copyable_v<OrderUpdateSignal>);
}

  //------------------------------------------------------------------------------------------------------------------//
