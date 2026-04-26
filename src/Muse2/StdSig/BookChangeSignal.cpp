#include "BookChangeSignal.hpp"

#include <Muse2/Common/MarketDataIO.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_SIGNAL_TYPE(BookChangeSignal);

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, BookChangeSignal::Action action)
  {
    switch (action)
    {
      case BookChangeSignal::Action::NOOP: os << "NOOP"; break;
      case BookChangeSignal::Action::ADD: os << "ADD"; break;
      case BookChangeSignal::Action::UPDATE: os << "UPDATE"; break;
      case BookChangeSignal::Action::DELETE: os << "DELETE"; break;
    }
    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void BookChangeSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const BookChangeSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)

    os << s.order.side << ' ' << s.priceLevelAction << " PL: " << s.priceLevel;

    if (s.orderAction != Action::NOOP)
      os << ' ' << s.orderAction << " ORDER: " << s.order;

    if (s.clear)
      os << " CLEAR";

    if (s.commit)
      os << " COMMIT";

    os << " APPL-RX: ";
    muse2::operator<<(os, s.applRxTime);
    os << " AAPL-TX:";
    muse2::operator<<(os, s.applTxTime);
    os << ' ' << s.updateCount;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void BookChangeSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    // TODO
  }

  //------------------------------------------------------------------------------------------------------------------//
