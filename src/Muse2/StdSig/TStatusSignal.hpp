#pragma once

#include <Muse2/Common/MarketData.hpp>
#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  struct TStatusSignal : public ScalarSignal<TStatusSignal>
  {
    static constexpr SigType TYPE = "TStatus";
    static constexpr SigVersion VERSION = 0;
    static const SigTypeID TYPE_ID;
    inline static const SigCSVHeadersList CSV_HEADERS = {"Exch Time", "Instr Status"};

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    explicit TStatusSignal(NanoTimestamp time = {}) : h(TYPE_ID, time, sizeof(TStatusSignal)) {}
    TStatusSignal(NanoTimestamp time, TStatus tstatus) : h(TYPE_ID, time, sizeof(TStatusSignal)), tstatus(tstatus) {}

    SigHeader h;
    TStatus tstatus;
  };

  static_assert(IsSignal_v<TStatusSignal>);
  static_assert(std::is_standard_layout_v<TStatusSignal> && std::is_trivially_copyable_v<TStatusSignal>);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
