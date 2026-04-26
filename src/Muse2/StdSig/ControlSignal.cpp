#include "ControlSignal.hpp"

#include <Muse2/Common/Registry.hpp>

#include <cmath>

namespace muse2::comp
{
  REGISTER_SIGNAL_TYPE(ControlSignal);

  void ControlSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const ControlSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    os << (s.enabled ? "enabled" : "disabled");
    if (s.volMult > 0.0)
      os << " volMult=" << s.volMult;
    if (std::isfinite(s.volIntercept))
      os << " volIntercept=" << s.volIntercept;
    if (s.maxPosition > 0.0)
      os << " maxPosition=" << s.maxPosition;
    if (std::isfinite(s.positionVolSlope))
      os << " positionSlope=" << s.positionVolSlope;
    if (std::isfinite(s.btcUsdtMacdCoeff))
      os << " btcMacdCoeff=" << s.btcUsdtMacdCoeff;
  }

  void ControlSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const ControlSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    os << int(s.enabled) << ',' << s.volMult << ',';
    if (std::isfinite(s.volIntercept))
      os << s.volIntercept;
    os << ',' << s.maxPosition << ',';
    if (std::isfinite(s.positionVolSlope))
      os << s.positionVolSlope;
    os << ',';
    if (std::isfinite(s.btcUsdtMacdCoeff))
      os << s.btcUsdtMacdCoeff;
  }
} // namespace muse2::comp
