#include "SymbolFilter.hpp"

#include "Exception.hpp"

#include <Muse2/Util/String.hpp>

#include <fstream>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  SymbolFilter SymbolFilter::fromFile(const std::filesystem::path& file)
  {
    std::ifstream ifs(file);

    if (!ifs)
    {
      std::stringstream ss;
      ss << "Failed to open " << file << " [" << strerror(errno) << "].";
      throw ConfigException(ss.str());
    }

    constexpr std::size_t MAX_FORMAT_LEN = 1024;
    char buf[MAX_FORMAT_LEN];

    ifs.getline(buf, MAX_FORMAT_LEN);

    if (!ifs)
    {
      std::stringstream ss;
      ss << "Error reading from " << file;
      if (errno)
        ss << " [" << strerror(errno) << "]";
      ss << '.';
      throw ConfigException(ss.str());
    }

    return SymbolFilter(buf);
  }

  //------------------------------------------------------------------------------------------------------------------//

  SymbolFilter::SymbolFilter()
  {
    std::fill(m_map.begin(), m_map.end(), true);
    buildRangeString();
  }

  //------------------------------------------------------------------------------------------------------------------//

  SymbolFilter::SymbolFilter(const std::string_view& config)
  {
    parse(config);
    buildRangeString();
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SymbolFilter::parse(const std::string_view& config)
  {
    auto parts = util::splitString(config, ",", true, false);

    if (parts.empty())
    {
      std::fill(m_map.begin(), m_map.end(), true);
    }
    else
    {
      std::fill(m_map.begin(), m_map.end(), false);

      for (const auto& part : parts)
      {
        if (part.size() == 1) // format: "X"
        {
          m_map[part[0]] = true;
        }
        else if (part.size() == 3 && part[1] == '-' && part[0] <= part[2]) // format: "X-Y"
        {
          for (char i = part[0]; i <= part[2]; i++)
            m_map[i] = true;
        }
        else
        {
          std::stringstream ss;
          ss << "Invalid symbol range spec: '" << part << "'.";
          throw ConfigException(ss.str());
        }
      }
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool SymbolFilter::isLimiting() const
  {
    return std::any_of(m_map.begin(), m_map.end(), [](bool n) { return n == false; });
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool SymbolFilter::isEmpty() const
  {
    return std::all_of(m_map.begin(), m_map.end(), [](bool n) { return n == false; });
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool SymbolFilter::intersects(const SymbolFilter& o) const
  {
    for (std::size_t i = 0; i < m_map.size(); ++i)
    {
      if (m_map[i] && o.m_map[i])
        return true;
    }

    return false;
  }

  //------------------------------------------------------------------------------------------------------------------//

  SymbolFilter& SymbolFilter::operator|=(const SymbolFilter& o)
  {
    for (std::size_t i = 0; i < m_map.size(); ++i)
      m_map[i] = m_map[i] || o.m_map[i];

    buildRangeString();

    return *this;
  }

  //------------------------------------------------------------------------------------------------------------------//

  SymbolFilter& SymbolFilter::operator&=(const SymbolFilter& o)
  {
    for (std::size_t i = 0; i < m_map.size(); ++i)
      m_map[i] = m_map[i] && o.m_map[i];

    buildRangeString();

    return *this;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SymbolFilter::buildRangeString()
  {
    constexpr char FROM_CHAR = '0';
    constexpr char TO_CHAR = 'z';

    std::ostringstream ss;
    bool empty = true;

    for (int startSeq = FROM_CHAR; startSeq <= TO_CHAR;)
    {
      if (m_map[startSeq])
      {
        auto endSeq = startSeq + 1;

        while (endSeq <= TO_CHAR && m_map[endSeq])
          ++endSeq;

        if (!empty)
          ss << ',';

        empty = false;

        ss << static_cast<char>(startSeq);

        if (endSeq - startSeq > 1)
          ss << '-' << static_cast<char>(endSeq - 1);

        startSeq = endSeq + 1;
      }
      else
      {
        ++startSeq;
      }
    }

    m_rangeString = ss.str();
  }

  //------------------------------------------------------------------------------------------------------------------//

  SymbolFilter operator|(const SymbolFilter& sf1, const SymbolFilter& sf2)
  {
    auto result = sf1;
    result |= sf2;
    return result;
  }

  //------------------------------------------------------------------------------------------------------------------//

  SymbolFilter operator&(const SymbolFilter& sf1, const SymbolFilter& sf2)
  {
    auto result = sf1;
    result &= sf2;
    return result;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const SymbolFilter& symbolFilter)
  {
    os << symbolFilter.getRangeString();
    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::istream& operator>>(std::istream& is, SymbolFilter& symbolFilter)
  {
    constexpr std::size_t N = 256;
    char buf[N];

    is.getline(buf, N);

    symbolFilter = SymbolFilter(buf);

    return is;
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
