#include "FloatWithBBOSignal.hpp"

#include <Muse2/Common/MarketDataIO.hpp>
#include <Muse2/Common/Registry.hpp>

namespace muse2::comp
{
  //-----------------------------------------------------------------------------------------------------------------//

  REGISTER_SIGNAL_TYPE(FloatWithBBOSignal);

  //-----------------------------------------------------------------------------------------------------------------//

  void FloatWithBBOSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const FloatWithBBOSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)

    os << s.value << ' ' << s.exchTime << ' ' << s.bid.price << '/' << s.bid.size << '/';
    os << s.bid.orderCount << " - " << s.ask.price << '/' << s.ask.size << '/' << s.ask.orderCount;
  }

  //-----------------------------------------------------------------------------------------------------------------//

  void FloatWithBBOSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const FloatWithBBOSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)

    os << s.value << ',' << s.exchTime << ',';
    os << s.bid.price << ',' << s.bid.size << ',' << s.bid.orderCount << ',';
    os << s.ask.price << ',' << s.ask.size << ',' << s.ask.orderCount;
  }

  //-----------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
