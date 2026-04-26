#include "Signal.hpp"

#include <Muse2/Util/String.hpp>

#include <cstring>
#include <iomanip>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//
  bool operator==(const SigHeader& o1, const SigHeader& o2)
  {
    return o1.time == o2.time && o1.sigSize == o2.sigSize && o1._headerOnly == o2._headerOnly && o1.typeId == o2.typeId;
  }

  //------------------------------------------------------------------------------------------------------------------//

  const std::regex* SigNameOrRegex::getRegex() const
  {
    if (auto ptr = std::get_if<1>(&m_data))
      return &std::get<std::regex>(*ptr);
    else
      return nullptr;
  }

  //------------------------------------------------------------------------------------------------------------------//

  const std::string* SigNameOrRegex::getRegexStr() const
  {
    if (auto ptr = std::get_if<RegexString>(&m_data))
      return &std::get<std::string>(*ptr);
    else
      return nullptr;
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool SigNameOrRegex::match(const SigName& sigName) const
  {
    if (auto sigNamePtr = getSigName())
    {
      return (sigNamePtr->empty() || *sigNamePtr == sigName);
    }
    else if (auto regexPtr = getRegex())
    {
      return std::regex_match(sigName.str, *regexPtr);
    }
    else
    {
      return false;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool SigNameOrRegex::match(
      const SigName& sigName, const std::string_view& outStringTemplate, std::string& outString) const
  {
    if (auto sigNamePtr = getSigName())
    {
      if (sigNamePtr->empty() || *sigNamePtr == sigName)
      {
        outString = outStringTemplate;
        return true;
      }
      else
      {
        return false;
      }
    }
    else if (auto subRegexPtr = getRegex())
    {
      return util::findReplace(*subRegexPtr, outStringTemplate, sigName.str, outString);
    }
    else
    {
      return false;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool SigNameOrRegex::isWildcard() const
  {
    if (auto sigNamePtr = getSigName())
    {
      return sigNamePtr->empty();
    }
    else if (holdsRegex())
    {
      return true;
    }
    else
    {
      return false; // or should we throw here?
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const SigNameOrRegex& sigNameOrRegex)
  {
    if (auto sigNamePtr = sigNameOrRegex.getSigName())
    {
      if (!sigNamePtr->empty())
        os << sigNamePtr;
      else
        os << SIGNAME_WILDCARD;
    }
    else if (auto regexStrPtr = sigNameOrRegex.getRegexStr())
    {
      os << regexStrPtr;
    }

    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const SigSym& sigSym)
  {
    os << sigSym.sigNameOrRegex << SIGNAL_SYMBOL_SEPARATOR << sigSym.symbolVenue;
    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool parseSigNameOrRegex(char* buf, SigNameOrRegex& sigNameOrRegex)
  {
    auto len = std::strlen(buf);
    if (buf[0] == '/')
    {
      if (len < 3 || buf[len - 1] != '/')
        return false;
      try
      {
        sigNameOrRegex = std::make_tuple(std::regex(buf + 1, len - 2), std::string(buf));
      }
      catch (const std::regex_error&)
      {
        return false;
      }
    }
    else if (buf[0] == SYMBOL_VENUE_WILDCARD_CHAR)
    {
      if (buf[1] == '\0')
        sigNameOrRegex = SigName();
      else
        return false;
    }
    else
    {
      sigNameOrRegex = buf;
    }

    return true;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::istream& operator>>(std::istream& is, SigNameOrRegex& sigNameOrRegex)
  {
    constexpr std::size_t N = 1024;

    char buf[N];

    is.getline(buf, N);

    if (is)
    {
      if (!parseSigNameOrRegex(buf, sigNameOrRegex))
        is.setstate(std::ios_base::failbit);
    }

    return is;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::istream& operator>>(std::istream& is, SigSym& sigSym)
  {
    constexpr std::size_t N = 1024;

    char buf[N];

    is.getline(buf, N);

    if (is)
    {
      auto sigSep = std::strchr(buf, SIGNAL_SYMBOL_SEPARATOR);
      char* symVen = nullptr;

      if (sigSep)
      {
        *sigSep = '\0';
        symVen = sigSep + 1;
      }

      //--------------------------------------------------------------------------------------------------------------//
      // Parse signal name or regex
      //--------------------------------------------------------------------------------------------------------------//

      if (!parseSigNameOrRegex(buf, sigSym.sigNameOrRegex))
      {
        is.setstate(std::ios_base::failbit);
        return is;
      }

      //--------------------------------------------------------------------------------------------------------------//
      // Parse symbol/venue.
      //--------------------------------------------------------------------------------------------------------------//

      if (symVen)
      {
        if (!parseSymbolVenue(symVen, sigSym.symbolVenue))
        {
          is.setstate(std::ios_base::failbit);
          return is;
        }
      }
      else
      {
        sigSym.symbolVenue.symbol = SYMBOL_WILDCARD;
        sigSym.symbolVenue.venue = VENUE_WILDCARD;
      }
    }

    return is;
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2