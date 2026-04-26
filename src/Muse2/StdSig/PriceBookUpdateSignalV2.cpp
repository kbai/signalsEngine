#include "PriceBookUpdateSignalV2.hpp"

#include <Muse2/Common/MarketDataIO.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_SIGNAL_TYPE(PriceBookUpdateSignalV2);

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, PriceBookUpdateSignalV2::Action action)
  {
    switch (action)
    {
      case PriceBookUpdateSignalV2::Action::ADD: os << "ADD"; break;
      case PriceBookUpdateSignalV2::Action::UPDATE: os << "UPDATE"; break;
      case PriceBookUpdateSignalV2::Action::DELETE: os << "DELETE"; break;
      default: os << "<unknown>"; break;
    }

    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void PriceBookUpdateSignalV2::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    auto& s = reinterpret_cast<const PriceBookUpdateSignalV2&>(sig);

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
         << s.updates[i].orderCount;
    }

    os << ']';
  }

  //------------------------------------------------------------------------------------------------------------------//

  void PriceBookUpdateSignalV2::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    auto& s = reinterpret_cast<const PriceBookUpdateSignalV2&>(sig);

    os << (s.isSnapshot ? "S" : "I") << ',' << s.updateCount;

    for (uint32_t i = 0; i < s.updateCount; ++i)
    {
      os << ',' << s.seqNo << ',' << s.updates[i].action << ',';
      muse2::operator<<(os, NanoTimestamp(NanoDuration(s.updates[i].exchTime)));
      os << ',' << s.updates[i].bookSide << ',' << Price(s.updates[i].price) << ',' << s.updates[i].size << ','
         << s.updates[i].orderCount;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void PriceBookUpdateSignalV2::setUpdateCount(SigDim newUpdateCount)
  {
    updateCount = newUpdateCount;
    h.sigSize = getSigSize(newUpdateCount);
  }

  //------------------------------------------------------------------------------------------------------------------//

