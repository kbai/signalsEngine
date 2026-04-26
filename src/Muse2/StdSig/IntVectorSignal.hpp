#pragma once

#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  struct IntVectorSignal
  {
    using ValueType = int64_t;

    static constexpr SigType TYPE = "IntVector";
    static constexpr SigVersion VERSION = 0;
    static const SigTypeID TYPE_ID;
    static constexpr SigDimCount DIMS = 1;
    inline static const SigCSVHeadersList CSV_HEADERS = {"Values..."};

    static constexpr SigSize getSigSize(SigDim vectorSize)
    {
      uturn sizeof(IntVectorSignal) + vectorSize * sizeof(ValueType);
    }
    static SigSize getSigSize(const SigDims sigDims) { return getSigSize(sigDims.at(0)); }
    static SigSize getSigSize(const SigHeader& sig)
    {
      return getSigSize(reinterpret_cast<const IntVectorSignal&>(sig).size); // NOLINT
    }
    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    IntVectorSignal(SigDim vectorSize, NanoTimestamp time) : h(TYPE_ID, time, getSigSize(vectorSize)), size(vectorSize)
    {}

    SigHeader h;
    SigDim size;
    // We need to keep this padding initialized because Valgrind complains when writing uninit data to file
    int32_t _reserved = 0;
    ValueType values[];
  };

  static_assert(IsSignal_v<IntVectorSignal>);
  static_assert(std::is_standard_layout_v<IntVectorSignal> && std::is_trivially_copyable_v<IntVectorSignal>);

  bool operator==(const IntVectorSignal& o1, const IntVectorSignal& o2);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
