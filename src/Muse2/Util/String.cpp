#include "String.hpp"
#include <exception>
#include <iostream>
#include <cstdlib>
namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  namespace
  {
    const std::regex SUBST_REGEX(R"((?:\\(\d+))|(?:\\\{(\d+)\}))");
  } // end namespace

  //------------------------------------------------------------------------------------------------------------------//

  bool parseBool(const std::string_view& token)
  {
    char buf[token.size()];
    std::memcpy(static_cast<char*>(buf), token.data(), token.size());
    std::transform(buf, buf + token.size(), buf, ::tolower); // NOLINT

    std::string_view lcToken(static_cast<char*>(buf), token.size());

    if (lcToken == "true" || lcToken == "yes" || lcToken == "on" || lcToken == "1")
      return true;
    else if (lcToken == "false" || lcToken == "no" || lcToken == "off" || lcToken == "0")
      return false;
    else
      throw std::invalid_argument("Invalid boolean value.");
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool findReplace(const std::regex& regex, const std::string_view& outStringTemplate, const std::string_view& inString,
      std::string& outString)
  {
    constexpr uint32_t TEN = 10;
    std::cmatch inStrMatches;

    if (!std::regex_match(inString.data(), inStrMatches, regex))
      return false;

    std::stringstream out;
    std::cmatch m, lastMatch;
    auto ptr = outStringTemplate.data();

    while (std::regex_search(ptr, m, SUBST_REGEX))
    {
      out << m.prefix();

      auto& indexSubMatch = m[1].matched ? m[1] : m[2];
      uint32_t index = 0;
      for (auto i = indexSubMatch.first; i != indexSubMatch.second; ++i)
        index = index * TEN + (*i - '0');

      out << inStrMatches[index];

      ptr += m.position(0) + m.length(0); // NOLINT

      lastMatch = std::move(m);
    }

    if (!lastMatch.empty())
      out << lastMatch.suffix();
    else
      out << outStringTemplate;

    outString = out.str();

    return true;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::string expandFormatString(const std::string_view& format, const FormatMap& formatMap)
  {
    std::stringstream ss;

    for (std::size_t i = 0; i < format.size(); i++)
    {
      if (format[i] != '%')
      {
        ss << format[i];
      }
      else
      {
        ++i;
        if (i == format.size())
          throw std::runtime_error("Incomplete format string.");

        if (format[i] == '%')
        {
          ss << '%';
        }
        else
        {
          auto itr = formatMap.find(format[i]);

          if (itr == formatMap.end())
            THROW_EX(std::runtime_error, "Unknown format spec %" << format[i] << '.');

          ss << itr->second;
        }
      }
    }

    return ss.str();
  }

  //------------------------------------------------------------------------------------------------------------------//

  namespace
  {
    inline bool isVarStart(char c) { return (c == '_' || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')); }

    inline bool isVarChar(char c)
    {
      return isVarStart(c) || (c >= '0' && c <= '9');
    }
  } // namespace

  std::string expandEnvVars(const std::string_view& input)
  {
    std::string out;
    out.reserve(input.size());

    for (std::size_t i = 0; i < input.size();)
    {
      // Allow escaping: \${VAR} -> ${VAR}
      if (input[i] == '\\' && i + 2 < input.size() && input[i + 1] == '$' && input[i + 2] == '{')
      {
        out.push_back('$');
        out.push_back('{');
        i += 3;
        continue;
      }

      if (input[i] != '$' || i + 1 >= input.size() || input[i + 1] != '{')
      {
        out.push_back(input[i]);
        ++i;
        continue;
      }

      // Parse ${...}
      i += 2; // skip ${
      if (i >= input.size())
        throw std::runtime_error("Incomplete environment placeholder (missing '}').");

      // Extract variable name
      if (!isVarStart(input[i]))
        throw std::runtime_error("Invalid environment placeholder (bad variable name).");

      const std::size_t nameStart = i;
      ++i;
      while (i < input.size() && isVarChar(input[i]))
        ++i;

      const std::string varName(input.substr(nameStart, i - nameStart));

      // Optional default: :-default
      std::string defaultVal;
      bool haveDefault = false;
      if (i + 1 < input.size() && input[i] == ':' && input[i + 1] == '-')
      {
        haveDefault = true;
        i += 2;
        const std::size_t defStart = i;
        while (i < input.size() && input[i] != '}')
          ++i;
        defaultVal = std::string(input.substr(defStart, i - defStart));
      }

      if (i >= input.size() || input[i] != '}')
        throw std::runtime_error("Incomplete environment placeholder (missing '}').");
      ++i; // skip }

      const char* env = std::getenv(varName.c_str());
      if (env && *env)
      {
        out.append(env);
      }
      else if (haveDefault)
      {
        out.append(defaultVal);
      }
      else
      {
        std::stringstream ss;
        ss << "Environment variable '" << varName << "' is not set.";
        throw std::runtime_error(ss.str());
      }
    }

    return out;
  }

  std::string& toUpper(std::string& s)
  {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c){return std::toupper(c);});
    return s;
  }

  std::string toUpperCopy(const std::string& s)
  {
    std::string ret(s);
    return toUpper(ret);
  }

  std::string toUpperCopy(const std::string_view& s){
    std::string ret(s);
    return toUpper(ret);
  }
}

  //------------------------------------------------------------------------------------------------------------------//
