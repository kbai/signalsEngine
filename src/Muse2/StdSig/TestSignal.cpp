#include "TestSignal.hpp"

#include <Muse2/Common/Registry.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_SIGNAL_TYPE(TestSignal);

  //------------------------------------------------------------------------------------------------------------------//

  void TestSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const TestSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    os << s.value;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void TestSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const TestSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    os << s.value;
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
