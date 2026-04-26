#include "ConsPriceBookCommitSignal.hpp"

#include <Muse2/Common/Registry.hpp>
   
namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  void ConsPriceBookCommitSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    auto& s = reinterpret_cast<const ConsPriceBookCommitSignal&>(sig);
    os << "seq: " << s.seqNo << " trackSeq: " << s.trackLevelsSeqNo << ' ' << s.topChangedLevel;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ConsPriceBookCommitSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    auto& s = reinterpret_cast<const ConsPriceBookCommitSignal&>(sig);
    os << s.seqNo << ',' << s.trackLevelsSeqNo << ',' << s.topChangedLevel;
  }

  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_SIGNAL_TYPE(ConsPriceBookCommitSignal);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
