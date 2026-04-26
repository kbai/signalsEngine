#pragma once

#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  struct MarkerSignal : public ScalarSignal<MarkerSignal>
  {
    static constexpr SigType TYPE = "Marker";
    static constexpr SigVersion VERSION = 0;
    static const SigTypeID TYPE_ID;
    inline static const SigCSVHeadersList CSV_HEADERS = {};

    static void prettyPrint(std::ostream& os, const SigHeader& sig) {}
    static void csvPrint(std::ostream& os, const SigHeader& sig) {}

    explicit MarkerSignal(NanoTimestamp time = {}) : h(TYPE_ID, time, sizeof(MarkerSignal)) {}

    SigHeader h;
  };

  static_assert(IsSignal_v<MarkerSignal>);
  static_assert(std::is_standard_layout_v<MarkerSignal> && std::is_trivially_copyable_v<MarkerSignal>);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
