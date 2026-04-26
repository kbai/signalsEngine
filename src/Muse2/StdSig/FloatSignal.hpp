#pragma once

#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  struct FloatSignal : public ScalarSignal<FloatSignal>
  {
    using ValueType = double;

    static constexpr SigType TYPE = "Float";
 //   static constexpr SigVersion VERSION = 0;
    static const SigTypeID TYPE_ID;
  //  inline static const SigCSVHeadersList CSV_HEADERS = {"Value"};
    static std::vector<std::string> getCsvHeaders(const SigDims& sigDims){return {"Value"};};

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    SigHeader h;
    ValueType value;

    explicit FloatSignal(NanoTimestamp time = {}) : h(TYPE_ID, time, sizeof(FloatSignal)) {}

    FloatSignal(NanoTimestamp time, ValueType value) : h(TYPE_ID, time, sizeof(FloatSignal)), value(value) {}
  };

  static_assert(IsSignal_v<FloatSignal>);
  static_assert(std::is_standard_layout_v<FloatSignal> && std::is_trivially_copyable_v<FloatSignal>);

  inline bool operator==(const FloatSignal& o1, const FloatSignal& o2) { return o1.h == o2.h && o1.value == o2.value; }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
