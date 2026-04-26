#include "BookImbalanceSignal.hpp"

#include <Muse2/Common/Registry.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_SIGNAL_TYPE(BookImbalanceSignal);

  //------------------------------------------------------------------------------------------------------------------//

  void BookImbalanceSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    const auto& s = reinterpret_cast<const BookImbalanceSignal&>(sig);
    os << s.bidWeightedSize << ',' << s.askWeightedSize << ',' << s.imbalance << ',' << s.bestBidPx << ','
       << s.bestAskPx;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void BookImbalanceSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    const auto& s = reinterpret_cast<const BookImbalanceSignal&>(sig);
    os << s.bidWeightedSize << ',' << s.askWeightedSize << ',' << s.imbalance << ',' << s.bestBidPx << ','
       << s.bestAskPx;
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
