#include "BookImbalanceDiffSignal.hpp"

#include <Muse2/Common/Registry.hpp>

namespace muse2::comp
{
  REGISTER_SIGNAL_TYPE(BookImbalanceDiffSignal);

  void BookImbalanceDiffSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    const auto& s = reinterpret_cast<const BookImbalanceDiffSignal&>(sig);
    os << s.bidWeightedSizeDiff << ',' << s.askWeightedSizeDiff << ',' << s.imbalanceDiff;
  }

  void BookImbalanceDiffSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    const auto& s = reinterpret_cast<const BookImbalanceDiffSignal&>(sig);
    os << s.bidWeightedSizeDiff << ',' << s.askWeightedSizeDiff << ',' << s.imbalanceDiff;
  }

} // namespace muse2::comp
