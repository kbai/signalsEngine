#include "OrderBookUpdateSignal.hpp"

#include <Muse2/Common/MarketDataIO.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_SIGNAL_TYPE(OrderBookUpdateSignal);

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, OrderBookUpdateSignal::Action action)
  {
    switch (action)
    {
      case OrderBookUpdateSignal::Action::ADD: os << "ADD"; break;
      case OrderBookUpdateSignal::Action::UPDATE: os << "UPDATE"; break;
      case OrderBookUpdateSignal::Action::DELETE: os << "DELETE"; break;
      default: os << unknown>"; break;
    }

    return os;
  }

  void OrderBookUpdateSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    auto& s = reinterpret_cast<const OrderBookUpdateSignal&>(sig);

    if (s.isSnapshot)
      os << "SNAPSHOT seq=" << s.seqNo;

    os << " [";

    for (uint32_t i = 0; i < s.updateCount; ++i)
    {
      if (i)
        os << ", ";

      os << s.updates[i].action << ' ';
      muse2::operator<<(os, NanoTimestamp(Clock::Duration(s.updates[i].exchTime)));
      os << ' ' << s.updates[i].bookSide << '/' << Price(s.updates[i].price) << '/' << s.updates[i].size << '/'
         << s.updates[i].orderId;
    }

    os << ']';
  }

  void OrderBookUpdateSignal::csvPrint(std::ostream& os, const SigHeader& sig) {}

  void OrderBookUpdateSignal::setUpdateCount(SigDim newUpdateCount)
  {
    updateCount = newUpdateCount;
    h.sigSize = getSigSize(newUpdateCount);
  }

  //------------------------------------------------------------------------------------------------------------------//
