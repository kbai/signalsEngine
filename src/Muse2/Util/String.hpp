#pragma once

#include "Exception.hpp"
#include "Opt.hpp"

#include <boost/lexical_cast.hpp>

#include <algorithm>
#include <cstring>
#include <map>
#include <regex>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  bool parseBool(const std::string_view& token);

  //------------------------------------------------------------------------------------------------------------------//

  template <typename T>
  const T& forwardRef(const T& t)
  {
    return t;
  }

  template <typename TCont, typename T = typename TCont::value_type, typename TGetter = const T&(const T&)>
  std::string joinStrings(const TCont& cont, const std::string_view& delim = ", ", TGetter getter = forwardRef)
  {
    bool d = false;
    std::stringstream ss;

    for (auto& c : cont)
    {
      if (d)
        ss << delim;
      else
        d = true;

      ss << getter(c);
    }

    return ss.str();
  }

  inline std::string_view leftTrim(const std::string_view& str, char ch = ' ')
  {
    auto pos = str.find_first_not_of(ch);
    if (pos == std::string_view::npos)
      return {};
    else
      return str.substr(pos);
  }

  inline std::string_view rightTrim(const std::string_view& str, char ch = ' ')
  {
    auto pos = str.find_last_not_of(ch);
    if (pos == std::string_view::npos)
      return {};
    else
      return str.substr(0, pos + 1);
  }

  inline std::string_view trim(const std::string_view& str, char ch = ' ') { return rightTrim(leftTrim(str, ch), ch); }

  template <typename T = std::string>
  std::vector<T> splitString(
      const std::string_view& str, const std::string_view& delim, bool trimSpaces, bool includeEmpty)
  {
    std::vector<T> substrs;

    std::string::size_type start = 0, end;
    auto strSize = str.size();

    do
    {
      end = str.find(delim, start);
      if (end == std::string_view::npos)
        end = strSize;

      auto ss = str.substr(start, end - start);

      if (trimSpaces)
        ss = trim(ss);

      if (!ss.empty() || includeEmpty)
      {
        if constexpr (std::is_same<T, bool>::value)
        {
          substrs.push_back(parseBool(ss));
        }
        else
        {
          try
          {
            substrs.push_back(boost::lexical_cast<T>(ss));
          }
          catch (const std::exception& ex)
          {
            std::stringstream sstr;
            sstr << "Cannot parse '" << ss << "'." << ex.what();
            throw std::runtime_error(sstr.str());
          }
        }
      }

      start = end + 1;
    } while (end != strSize);

    return substrs;
  }

  inline char* splitOffSuffix(char* str, char sep = '.')
  {
    for (std::size_t i = 0; str[i]; i++)
    {
      if (str[i] == sep)
      {
        str[i] = '\0';
        return str + i + 1;
      }
    }

    return nullptr;
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool findReplace(const std::regex& regex, const std::string_view& outStringTemplate, const std::string_view& inString,
      std::string& outString);

  //------------------------------------------------------------------------------------------------------------------//
  template <typename TFunction>
  void parseKeyValuePairs(const std::string_view& str, char pairSep, char listSep, const TFunction& f)
  {
    if (str.empty())
      return;

    std::size_t pos = 0;

    char sepArray[] = {pairSep, listSep};
    std::string_view seps(sepArray, 2);

    do
    {
      auto keyPos = pos;

      pos = str.find_first_of(seps, pos);

      auto keyLen = (pos != std::string_view::npos) ? pos - keyPos : str.size() - keyPos;

      if (pos == std::string_view::npos || str[pos] == listSep)
      {
        f(std::string_view(str.data() + keyPos, keyLen), std::string_view());
      }
      else
      {
        pos++;
        auto valPos = pos;

        pos = str.find_first_of(seps, pos);

        if (_unlikely(pos != std::string_view::npos && str[pos] == pairSep))
          throw std::invalid_argument("Invalid input string.");

        auto valLen = (pos != std::string_view::npos) ? pos - valPos : str.size() - valPos;

        f(std::string_view(str.data() + keyPos, keyLen), std::string_view(str.data() + valPos, valLen));
      }

      if (pos != std::string_view::npos)
        pos++;
    } while (pos != std::string_view::npos);
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TFunction>
  void tokenize(const std::string_view& str, char separator, const TFunction& f)
  {
    if (str.empty())
      return;

    std::size_t pos = 0;

    while (true)
    {
      auto sepPos = str.find(separator, pos);

      if (sepPos != std::string_view::npos)
      {
        if constexpr (std::is_same_v<std::invoke_result_t<TFunction, std::string_view>, bool>)
        {
          if (f(std::string_view(str.data() + pos, sepPos - pos)) == false)
            return;
        }
        else
        {
          f(std::string_view(str.data() + pos, sepPos - pos));
        }

        pos = sepPos + 1;
      }
      else
      {
        f(std::string_view(str.data() + pos, str.size() - pos));
        return;
      }
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  using FormatMap = std::map<char, std::string>;

  std::string expandFormatString(const std::string_view& format, const FormatMap& formatMap);

  /**
   * Expands environment variable placeholders in the form ${VAR} or ${VAR:-default}.
   *
   * - ${VAR} resolves to getenv("VAR"), throws if undefined/empty.
   * - ${VAR:-default} resolves to getenv("VAR") when defined and non-empty, otherwise to "default".
   * - \\${VAR} escapes expansion and yields literal "${VAR}".
   */
  std::string expandEnvVars(const std::string_view& input);

  std::string& toUpper(std::string& s);
  std::string toUpperCopy(const std::string& s);
  std::string toUpperCopy(const std::string_view& s); 


  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::util
