#pragma once

#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  struct TestSignal : public ScalarSignal<TestSignal>
  {
    using ValueType = double;

    static constexpr SigType TYPE = "Test";
    static constexpr SigVersion VERSION = 0;
    static const SigTypeID TYPE_ID;
    inline static const SigCSVHeadersList CSV_HEADERS = {"Value"};

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    SigHeader h;
    ValueType value;

    explicit TestSignal(NanoTimestamp time = {}) : h(TYPE_ID, time, sizeof(TestSignal)) {}

    TestSignal(NanoTimestamp time, ValueType value) : h(TYPE_ID, time, sizeof(TestSignal)), value(value) {}
  };

  /*struct TestSignal
  {
    using ValueType = double;

    static constexpr SigType TYPE = "Test";
    static constexpr SigVersion VERSION = 1;
    static constexpr SigDimCount DIMS = 1;
    static const SigTypeID TYPE_ID;
    inline static const SigCSVHeadersList CSV_HEADERS = {"Value"};

    static SigSize getSigSize(SigDim vectorSize) { return sizeof(TestSignal) + vectorSize * sizeof(ValueType); }
    static SigSize getSigSize(const SigDims& sigDims) { return getSigSize(sigDims.at(0)); }
    static SigSize getSigSize(const SigHeader& sig)
    {
      return getSigSize(reinterpret_cast<const TestSignal&>(sig).size); // NOLINT
    }

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    SigHeader h;
    ValueType value;
    SigDim size = 0;
    ValueType values[];

    explicit TestSignal(SigDim vectorSize, NanoTimestamp time = {}) : h(TYPE_ID, time, getSigSize(vectorSize)),
        size(vectorSize) {}
  };*/

  static_assert(IsSignal_v<TestSignal>);
  static_assert(std::is_standard_layout_v<TestSignal> && std::is_trivially_copyable_v<TestSignal>);

  inline bool operator==(const TestSignal& o1, const TestSignal& o2) { return o1.h == o2.h && o1.value == o2.value; }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
