#include "SymbolTypes.hpp"

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const SymbolVenue& sv)
  {
    os << sv.symbol;
    if (sv.venue)
      os << SYMBOL_VENUE_SEPARATOR << sv.venue;
    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool parseSymbolVenue(char* buf, SymbolVenue& sv)
  {
    auto sep = std::strrchr(buf, SYMBOL_VENUE_SEPARATOR);
    if (sep)
    {
      *sep = '\0';

      if (buf[0] == '\0' || sep[1] == '\0')
        return false;

      sv.symbol = buf;
      sv.venue = sep + 1;
    }
    else
    {
      if (buf[0] == '\0')
        return false;

      sv.symbol = buf;
      sv.venue = Venue();
    }

    if ((sv.symbol.str[0] == SYMBOL_VENUE_WILDCARD_CHAR && sv.symbol.str[1] != '\0')
        || (sv.venue.str[0] == SYMBOL_VENUE_WILDCARD_CHAR && sv.venue.str[1] != '\0'))
      return false;

    return true;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::istream& operator>>(std::istream& is, SymbolVenue& sv)
  {
    constexpr std::size_t N = Symbol::MAX_LEN + sizeof(SYMBOL_VENUE_SEPARATOR) + Venue::MAX_LEN + 1;
    char buf[N];

    is.getline(static_cast<char*>(buf), N);

    if (is)
    {
      if (!parseSymbolVenue(static_cast<char*>(buf), sv))
        is.setstate(std::ios_base::failbit);
    }

    return is;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const SymbolVenueRef& sv)
  {
    os << sv.symbol;
    if (sv.venue)
      os << SYMBOL_VENUE_SEPARATOR << sv.venue;
    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
