#pragma once

#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  struct SigMarkerSignal : public ScalarSignal<SigMarkerSignal>
  {
    static constexpr SigType TYPE = "SigMarker";
    static constexpr SigVersion VERSION = 0;
    static const SigTypeID TYPE_ID;
    inline static const SigCSVHeadersList CSV_HEADERS = {"SigName"};

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    explicit SigMarkerSignal(NanoTimestamp time = {}) : h(TYPE_ID, time, sizeof(SigMarkerSignal)) {}
    SigMarkerSignal(NanoTimestamp time, const SigName& sigName)
      : h(TYPE_ID, time, sizeof(SigMarkerSignal)), sigName(sigName)
    {}

    SigHeader h;
    SigName sigName;
  };

  static_assert(IsSignal_v<SigMarkerSignal>);
  static_assert(std::is_standard_layout_v<SigMarkerSignal> && std::is_trivially_copyable_v<SigMarkerSignal>);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
