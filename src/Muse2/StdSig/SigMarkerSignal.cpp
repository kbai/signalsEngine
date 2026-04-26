#include "SigMarkerSignal.hpp"

#include <Muse2/Common/Registry.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_SIGNAL_TYPE(SigMarkerSignal);

  //------------------------------------------------------------------------------------------------------------------//

  void SigMarkerSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const SigMarkerSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    os << s.sigName;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigMarkerSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const SigMarkerSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    os << s.sigName;
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
