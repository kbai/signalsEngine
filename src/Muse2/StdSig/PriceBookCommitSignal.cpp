#include "PriceBookCommitSignal.hpp"

#include <Muse2/Common/Registry.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  void PriceBookCommitSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    auto& s = reinterpret_cast<const PriceBookCommitSignal&>(sig);
    os << "seq: " << s.seqNo << " trackSeq: " << s.trackLevelsSeqNo << ' ' << s.topChangedLevel;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void PriceBookCommitSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    auto& s = reinterpret_cast<const PriceBookCommitSignal&>(sig);
    os << s.seqNo << ',' << s.trackLevelsSeqNo << ',' << s.topChangedLevel;
  }

  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_SIGNAL_TYPE(PriceBookCommitSignal);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
