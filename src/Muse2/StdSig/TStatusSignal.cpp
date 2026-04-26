#include "TStatusSignal.hpp"

#include <Muse2/Common/MarketDataIO.hpp>
#include <Muse2/Common/Registry.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_SIGNAL_TYPE(TStatusSignal);

  //------------------------------------------------------------------------------------------------------------------//

  void TStatusSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const TStatusSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    os << s.tstatus;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void TStatusSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const TStatusSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)

    os << s.tstatus.exchTime << ',' << s.tstatus.instrState;
  }

  //------------------------------------------------------------------------------------------------------------------//
