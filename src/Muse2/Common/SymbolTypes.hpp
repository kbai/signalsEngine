#pragma once

#include "StringID.hpp"

#include <Muse2/Util/ArithmeticTypeWrapper.hpp>
#include <Muse2/Util/Hash.hpp>

#include <cstdint>
#include <iostream>
#include <vector>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  struct SymbolStringIDTraits
  {
    static constexpr std::size_t MAX_LEN = 15;
  };

  using Symbol = StringID<SymbolStringIDTraits>;

  struct VenueStringIDTraits
  {
    static constexpr std::size_t MAX_LEN = 7;
  };

  using Venue = StringID<VenueStringIDTraits>;

  constexpr char SYMBOL_VENUE_WILDCARD_CHAR = '*';

  constexpr Symbol SYMBOL_WILDCARD = Symbol(SYMBOL_VENUE_WILDCARD_CHAR);
  constexpr Venue VENUE_WILDCARD = Venue(SYMBOL_VENUE_WILDCARD_CHAR);

  constexpr char SYMBOL_VENUE_SEPARATOR = '.';

  //------------------------------------------------------------------------------------------------------------------//

  struct SymbologyStringIDTraits
  {
    static constexpr std::size_t MAX_LEN = 15;
  };

  using Symbology = StringID<SymbologyStringIDTraits>;

  //------------------------------------------------------------------------------------------------------------------//

  struct SymbolVenue
  {
    bool operator==(const SymbolVenue& sv) const { return symbol == sv.symbol && venue == sv.venue; }

    bool operator<(const SymbolVenue& o) const
    {
      return symbol < o.symbol || ((symbol == o.symbol) && venue < o.venue);
    }

    std::size_t hash() const noexcept
    {
      std::size_t h = 0;
      util::hashCombine(h, symbol);
      util::hashCombine(h, venue);
      return h;
    }

    bool empty() const { return symbol.empty(); }

    operator bool() const { return !empty(); } // NOLINT(google-explicit-constructor)

    Symbol symbol;
    Venue venue;
  };

  //------------------------------------------------------------------------------------------------------------------//

  struct SymbolVenueRef
  {
    bool operator==(const SymbolVenue& sv) const { return symbol == sv.symbol && venue == sv.venue; }

    bool operator<(const SymbolVenue& o) const
    {
      return symbol < o.symbol || ((symbol == o.symbol) && venue < o.venue);
    }

    std::size_t hash() const noexcept
    {
      std::size_t h = 0;
      util::hashCombine(h, symbol);
      util::hashCombine(h, venue);
      return h;
    }

    const Symbol& symbol;
    const Venue& venue;
  };

  //------------------------------------------------------------------------------------------------------------------//

  struct SymbolIndexTraits
  {
    using ValueType = uint32_t;
    static constexpr ValueType UNDEFINED_VALUE = std::numeric_limits<ValueType>::max();
  };

  struct VenueIndexTraits
  {
    using ValueType = uint32_t;
    static constexpr ValueType UNDEFINED_VALUE = std::numeric_limits<ValueType>::max();
  };

  struct SymbolVenueIndexTraits
  {
    using ValueType = uint32_t;
    static constexpr ValueType UNDEFINED_VALUE = std::numeric_limits<ValueType>::max();
  };

  using SymbolIndex = util::ArithmeticTypeWrapper<SymbolIndexTraits>;
  using VenueIndex = util::ArithmeticTypeWrapper<VenueIndexTraits>;
  using SymbolVenueIndex = util::ArithmeticTypeWrapper<SymbolVenueIndexTraits>;

  //------------------------------------------------------------------------------------------------------------------//

  enum class SymbolKeyID
  {
    SYMBOL,
    VENUE,
    SYMBOL_VENUE
  };

  //------------------------------------------------------------------------------------------------------------------//

  struct SymbolTraits
  {
    using IndexType = SymbolIndex;
    using StringType = Symbol;
    static constexpr SymbolKeyID ID = SymbolKeyID::SYMBOL;
    static constexpr auto MNEMONIC = "Symbol";
  };

  struct VenueTraits
  {
    using IndexType = VenueIndex;
    using StringType = Venue;
    static constexpr SymbolKeyID ID = SymbolKeyID::VENUE;
    static constexpr auto MNEMONIC = "Venue";
  };

  struct SymbolVenueTraits
  {
    using IndexType = SymbolVenueIndex;
    using StringType = SymbolVenue;
    static constexpr SymbolKeyID ID = SymbolKeyID::SYMBOL_VENUE;
    static constexpr auto MNEMONIC = "SymbolVenue";
  };

  //------------------------------------------------------------------------------------------------------------------//

  const std::vector<std::tuple<SymbolKeyID, std::string>> SYMBOL_KEY_MNEMONIC_MAP
      = {{SymbolTraits::ID, SymbolTraits::MNEMONIC}, {VenueTraits::ID, VenueTraits::MNEMONIC},
          {SymbolVenueTraits::ID, SymbolVenueTraits::MNEMONIC}};

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const SymbolVenue&);
  bool parseSymbolVenue(char* buf, SymbolVenue& sv);
  std::istream& operator>>(std::istream& is, SymbolVenue&);
  std::ostream& operator<<(std::ostream& os, const SymbolVenueRef&);

  //------------------------------------------------------------------------------------------------------------------//

  /**
   * @brief Symbology converter interface.
   */
  struct SymConverter
  {
    SymConverter() = default;
    SymConverter(const SymConverter&) = delete;
    SymConverter(SymConverter&&) = delete;

    virtual ~SymConverter() noexcept = default;

    SymConverter& operator=(const SymConverter&) = delete;
    SymConverter& operator=(SymConverter&&) = delete;

    /**
     * @brief Convert symbol.
     *
     * @param inSymbol Input symbol. Implementations must handle <code>nullptr</code>.
     * @param outSymbol Output symbol.
     * @throws @ref SymConverterException if conversion is not possible.
     */
    virtual void convert(const char* inSymbol, Symbol& outSymbol) const = 0;

    /**
     * @brief Convert symbol.
     *
     * @param inSymbol Input symbol.
     * @param outSymbol Output symbol.
     * @throws @ref SymConverterException if conversion is not possible.
     */
    void convert(const Symbol& inSymbol, Symbol& outSymbol) const { convert(inSymbol.str, outSymbol); }
  };

  //------------------------------------------------------------------------------------------------------------------//

  class PassThroughSymConverter : public SymConverter
  {
    void convert(const char* inSymbol, Symbol& outSymbol) const final { outSymbol = inSymbol; }
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2

//--------------------------------------------------------------------------------------------------------------------//

namespace std
{
  //------------------------------------------------------------------------------------------------------------------//

  template <>
  struct hash<::muse2::SymbolVenue>
  {
    std::size_t operator()(const ::muse2::SymbolVenue& s) const noexcept { return s.hash(); }
  };

  //------------------------------------------------------------------------------------------------------------------//

  template <>
  struct hash<::muse2::SymbolVenueRef>
  {
    std::size_t operator()(const ::muse2::SymbolVenueRef& s) const noexcept { return s.hash(); }
  };

  //------------------------------------------------------------------------------------------------------------------//

  template <>
  struct hash<std::tuple<::muse2::Symbology, ::muse2::Symbology>>
  {
    std::size_t operator()(const std::tuple<::muse2::Symbology, ::muse2::Symbology>& t) const noexcept
    {
      std::size_t h = 0;
      ::muse2::util::hashCombine(h, std::get<0>(t).hash());
      ::muse2::util::hashCombine(h, std::get<1>(t).hash());
      return h;
    }
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace std
