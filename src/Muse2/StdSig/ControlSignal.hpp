#pragma once

#include <Muse2/Common/Signal.hpp>

#include <limits>

namespace muse2::comp
{
  struct ControlSignal : public ScalarSignal<ControlSignal>
  {
    static constexpr SigType TYPE = "Control";
    static const SigTypeID TYPE_ID;
    static std::vector<std::string> getCsvHeaders(const SigDims&) { return {"enabled", "volMult", "volIntercept", "maxPosition", "positionSlope", "btcMacdCoeff"}; }

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    SigHeader h;
    uint8_t enabled{1};
    // Optional runtime override. When <= 0.0, downstream nodes should treat this as "unset".
    double volMult{0.0};
    // Optional runtime override. Any finite value is accepted; NaN means "unset".
    double volIntercept{std::numeric_limits<double>::quiet_NaN()};
    // Optional runtime override. When <= 0.0, downstream nodes should treat this as "unset".
    double maxPosition{0.0};
    // Optional runtime override. When non-finite (NaN/inf), downstream nodes should treat this as "unset".
    double positionVolSlope{std::numeric_limits<double>::quiet_NaN()};
    // Optional runtime override for the BTCUSDT MACD contribution to trader fair value.
    double btcUsdtMacdCoeff{std::numeric_limits<double>::quiet_NaN()};

    explicit ControlSignal(NanoTimestamp time = {}) : h(TYPE_ID, time, sizeof(ControlSignal)) {}
    ControlSignal(
        NanoTimestamp time,
        bool enabled_,
        double volMult_ = 0.0,
        double volIntercept_ = std::numeric_limits<double>::quiet_NaN(),
        double maxPosition_ = 0.0,
        double positionVolSlope_ = std::numeric_limits<double>::quiet_NaN(),
        double btcUsdtMacdCoeff_ = std::numeric_limits<double>::quiet_NaN())
      : h(TYPE_ID, time, sizeof(ControlSignal))
      , enabled(enabled_ ? 1 : 0)
      , volMult(volMult_)
      , volIntercept(volIntercept_)
      , maxPosition(maxPosition_)
      , positionVolSlope(positionVolSlope_)
      , btcUsdtMacdCoeff(btcUsdtMacdCoeff_)
    {
    }
  };

  static_assert(IsSignal_v<ControlSignal>);
  static_assert(std::is_standard_layout_v<ControlSignal> && std::is_trivially_copyable_v<ControlSignal>);
} // namespace muse2::comp
