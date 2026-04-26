#include "IntVectorSignal.hpp"

#include <Muse2/Common/Registry.hpp>

#include <sstream>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_SIGNAL_TYPE(IntVectorSignal);

  //------------------------------------------------------------------------------------------------------------------//

  void IntVectorSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const IntVectorSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)

    if (s.size)
      os << s.values[0];

    for (uint32_t i = 1; i < s.size; i++)
      os << ", " << s.values[i];
  }

  //------------------------------------------------------------------------------------------------------------------//

  void IntVectorSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const IntVectorSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)

    for (SigDim i = 0; i < s.size; i++)
      os << ',' << s.values[i];
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool operator==(const IntVectorSignal& o1, const IntVectorSignal& o2)
  {
    if o1.size == o2.size)
    {
      for (SigDim i = 0; i < o1.size; ++i)
      {
        if (o1.values[i] != o2.values[i])
          return false;
      }

      return true;
    }
    else
    {
      return false;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
