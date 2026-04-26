#pragma once

#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  struct IntSignal : public ScalarSignal<IntSignal>
  {
    using ValueType = int64_t;

    static constexpr SigType TYPE = "Int";
   // static constexpr SigVersion VERSION = 0;
    static const SigTypeID TYPE_ID;
   // inline static const SigCSVHeadersList CSV_HEADERS = {"Value"};
    static std::vector<std::string> getCsvHeaders(const SigDims& sigDims){return {"Value"};};

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    explicit IntSignal(NanoTimestamp time = {}) : h(TYPE_ID, time, sizeof(IntSignal)) {}

    IntSignal(NanoTimestamp time, ValueType value) : h(TYPE_ID, time, sizeof(IntSignal)), value(value) {}

    SigHeader h;
    ValueType value;
  };

  static_assert(IsSignal_v<IntSignal>);
  static_assert(std::is_standard_layout_v<IntSignal> && std::is_trivially_copyable_v<IntSignal>);

  inline bool operator==(const IntSignal& o1, const IntSignal& o2) { return o1.h == o2.h && o1.value == o2.value; }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
