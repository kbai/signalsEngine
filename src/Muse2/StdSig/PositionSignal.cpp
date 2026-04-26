#include "PositionSignal.hpp"

#include <Muse2/Common/Engine.hpp>
#include <Muse2/Common/Registry.hpp>

namespace muse2::comp
{
  REGISTER_SIGNAL_TYPE(PositionSignal);

  void PositionSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    const auto& s = reinterpret_cast<const PositionSignal&>(sig);
    os << s.positionQty << "," << s.entryPx;
  }

  void PositionSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    const auto& s = reinterpret_cast<const PositionSignal&>(sig);
    os << s.positionQty << "," << s.entryPx;
  }

} // namespace muse2::comp
