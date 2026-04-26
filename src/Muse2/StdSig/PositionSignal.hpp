#pragma once

#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  struct PositionSignal : public ScalarSignal<PositionSignal>
  {
    using ValueType = double;

    static constexpr SigType TYPE = "Position";
    static const SigTypeID TYPE_ID;

    static std::vector<std::string> getCsvHeaders(const SigDims& /*sigDims*/)
    {
      return {"PositionQty", "EntryPx"};
    }

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    SigHeader h;
    ValueType positionQty;
    ValueType entryPx;

    explicit PositionSignal(NanoTimestamp time = {}) : h(TYPE_ID, time, sizeof(PositionSignal)), positionQty(0.0), entryPx(0.0) {}

    PositionSignal(NanoTimestamp time, ValueType positionQty, ValueType entryPx)
      : h(TYPE_ID, time, sizeof(PositionSignal)), positionQty(positionQty), entryPx(entryPx)
    {}
  };

  static_assert(IsSignal_v<PositionSignal>);
  static_assert(std::is_standard_layout_v<PositionSignal> && std::is_trivially_copyable_v<PositionSignal>);

  inline bool operator==(const PositionSignal& o1, const PositionSignal& o2)
  {
    return o1.h == o2.h && o1.positionQty == o2.positionQty && o1.entryPx == o2.entryPx;
  }

} // namespace muse2::comp
