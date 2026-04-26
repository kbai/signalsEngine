#include "Misc.hpp"

#include <boost/algorithm/string.hpp>

namespace muse2::util
{

std::vector<std::string> parseSymbolList(std::string_view csv)
{
  std::string s(csv);
  boost::algorithm::trim(s);
  if (s.empty())
    return {};

  std::vector<std::string> parts;
  boost::algorithm::split(
      parts, s, boost::algorithm::is_any_of(",; \t\n\r"), boost::algorithm::token_compress_on);

  std::vector<std::string> out;
  out.reserve(parts.size());
  for (auto& p : parts)
  {
    boost::algorithm::trim(p);
    if (p.empty())
      continue;
    boost::algorithm::to_upper(p);
    out.push_back(p);
  }
  return out;
}

} // namespace muse2::util
