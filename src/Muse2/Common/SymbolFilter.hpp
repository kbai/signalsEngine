#pragma once

#include "SymbolTypes.hpp"

#include <array>
#include <filesystem>
#include <iostream>
#include <limits>
#include <string_view>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  class SymbolFilter
  {
  public:
    static SymbolFilter fromFile(const std::filesystem::path& file);

    SymbolFilter();
    explicit SymbolFilter(const std::string_view& config);
    SymbolFilter(const SymbolFilter&) = default;
    SymbolFilter(SymbolFilter&&) = default;
    ~SymbolFilter() = default;

    SymbolFilter& operator=(const SymbolFilter&) = default;
    SymbolFilter& operator=(SymbolFilter&&) = default;

    const std::string& getRangeString() const { return m_rangeString; }

    bool isAccepted(const Symbol& symbol) const { return symbol.str[0] >= 0 && m_map[symbol.str[0]]; }

    bool isAccepted(const char* symbol) const { return symbol[0] >= 0 && m_map[symbol[0]]; }

    bool isAccepted(const std::string& symbol) const { return symbol[0] >= 0 && m_map[symbol[0]]; }

    bool isAccepted(const std::string_view& symbol) const { return symbol[0] >= 0 && m_map[symbol[0]]; }

    template <typename TContainer>
    void filter(TContainer& container) const
    {
      auto itr = std::remove_if(
          container.begin(), container.end(), [this](const auto& symbol) { return !this->isAccepted(symbol); });
      container.erase(itr, container.end());
    }

    bool isLimiting() const;
    bool isEmpty() const;
    bool intersects(const SymbolFilter& o) const;

    SymbolFilter& operator|=(const SymbolFilter& o);
    SymbolFilter& operator&=(const SymbolFilter& o);

  private:
    std::string m_rangeString;
    std::array<bool, std::numeric_limits<char>::max() + 1> m_map;

    void parse(const std::string_view& config);
    void buildRangeString();
  };

  //------------------------------------------------------------------------------------------------------------------//

  SymbolFilter operator|(const SymbolFilter& sf1, const SymbolFilter& sf2);
  SymbolFilter operator&(const SymbolFilter& sf1, const SymbolFilter& sf2);

  std::ostream& operator<<(std::ostream& os, const SymbolFilter& symbolFilter);
  std::istream& operator>>(std::istream& is, SymbolFilter& symbolFilter);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
