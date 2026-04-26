#pragma once

#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  struct FloatVectorSignal
  {
    using ValueType = double;


    // static constexpr SigType TYPE = "Float";
 //   static constexpr SigVersion VERSION = 0;
    // static const SigTypeID TYPE_ID;
  //  inline static const SigCSVHeadersList CSV_HEADERS = {"Value"};
    // static std::vector<std::string> getCsvHeaders(const SigDims& sigDims){return {"Value"};};


    static constexpr SigType TYPE = "FloatVec";
    // static constexpr SigVersion VERSION = 0;
    static constexpr SigDimCount DIMS = 1;
    static const SigTypeID TYPE_ID;
    // inline static const SigCSVHeadersList CSV_HEADERS = {"Values..."};
    static std::vector<std::string> getCsvHeaders(const SigDims& sigDims){return {"Value..."};};

    static SigSize getSigSize(SigDim vectorSize) { return sizeof(FloatVectorSignal) + vectorSize * sizeof(ValueType); }
    static SigSize getSigSize(const SigDims& sigDims) { return getSigSize(sigDims.at(0)); }
    static SigSize getSigSize(const SigHeader& sig)
    {
      return getSigSize(reinterpret_cast<const FloatVectorSignal&>(sig).size); // NOLINT
    }
    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    FloatVectorSignal(SigDim vectorSize, NanoTimestamp time)
      : h(TYPE_ID, time, getSigSize(vectorSize)), size(vectorSize)
    {}

    SigHeader h;
    SigDim size;
    // We need to keep this padding initialized because Valgrind complains when writing uninit data to file
    int32_t _reserved = 0;
    ValueType values[];
  };

  static_assert(IsSignal_v<FloatVectorSignal>);
  static_assert(std::is_standard_layout_v<FloatVectorSignal> && std::is_trivially_copyable_v<FloatVectorSignal>);

  bool operator==(const FloatVectorSignal& o1, const FloatVectorSignal& o2);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
