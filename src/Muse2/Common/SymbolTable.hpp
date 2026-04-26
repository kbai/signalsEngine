#pragma once

#include "SymbolTypes.hpp"

#include "Exception.hpp"

#include <Muse2/Util/Misc.hpp>
#include <Muse2/Util/ShmemKeyIndexMap.hpp>

#include <cstdint>
#include <limits>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  using util::Local, util::SharedNew, util::SharedResume, util::SharedAttach;

  struct SymbolTableExceptionTraits
  {
    static constexpr auto DEFAULT_MSG = "Symbol table error - see log.";
  };

  using SymbolTableException = ExceptionT<SymbolTableExceptionTraits>;

  //------------------------------------------------------------------------------------------------------------------//

  class SymbolTable
  {
  public:
    using SymbolKeyIndexMap = util::ShmemKeyIndexMap<SymbolIndex::ValueType, Symbol>;
    using VenueKeyIndexMap = util::ShmemKeyIndexMap<VenueIndex::ValueType, Venue>;

    static constexpr SymbolKeyIndexMap::Magic SYMBOL_SHMEM_MAGIC = 0x45ba49c4de8ebba3;
    static constexpr VenueKeyIndexMap::Magic VENUE_SHMEM_MAGIC = 0x45ba49c4de8ebba4;

    static SymbolIndex toSymbolIndex(SymbolVenueIndex index, uint32_t symbolCapacity) noexcept
    {
      return index % symbolCapacity;
    }

    static VenueIndex toVenueIndex(SymbolVenueIndex index, uint32_t symbolCapacity) noexcept
    {
      return index / symbolCapacity;
    }

    SymbolTable() = default;
    SymbolTable(Local, uint32_t symbolCapacity, uint32_t venueCapacity);
    SymbolTable(SharedNew, const std::string_view& instance, uint32_t symbolCapacity, uint32_t venueCapacity,
        bool failIfExists);
    SymbolTable(SharedResume, const std::string_view& instance, uint32_t symbolCapacity, uint32_t venueCapacity);
    SymbolTable(SharedAttach, const std::string_view& instance);

    bool isInitialized() const { return m_symbolMap.isInitialized() && m_venueMap.isInitialized(); }

    uint32_t getSymbolCapacity() const noexcept { return m_symbolMap.getCapacity(); }

    uint32_t getSymbolCount() const noexcept { return m_symbolMap.getSize(); }

    uint32_t getVenueCapacity() const noexcept { return m_venueMap.getCapacity(); }

    uint32_t getVenueCount() const noexcept { return m_venueMap.getSize(); }

    uint32_t getSymbolVenueCapacity() const noexcept { return m_symbolMap.getCapacity() * m_venueMap.getCapacity(); }

    template <typename TKeyTraits>
    uint32_t getCapacity() const noexcept
    {
      if constexpr (std::is_same_v<TKeyTraits, SymbolTraits>)
        return getSymbolCapacity();
      else if constexpr (std::is_same_v<TKeyTraits, VenueTraits>)
        return getVenueCapacity();
      else if constexpr (std::is_same_v<TKeyTraits, SymbolVenueTraits>)
        return getSymbolVenueCapacity();
      else
        static_assert(util::ALWAYS_FALSE_V<TKeyTraits>, "Unexpected type.");
    }

    bool isValidIndex(SymbolIndex index) const { return index < getSymbolCount(); }

    bool isValidIndex(VenueIndex index) const { return index < getVenueCount(); }

    bool isValidIndex(SymbolVenueIndex index) const
    {
      return isValidIndex(toSymbolIndex(index)) && isValidIndex(toVenueIndex(index));
    }

    /**
     *
     * *Indices are not checked for validity!*
     *
     * @param symbolIndex
     * @param venueIndex
     * @return
     */
    SymbolVenue getSymbolVenue(SymbolIndex symbolIndex, VenueIndex venueIndex) const noexcept
    {
      return {m_symbolMap.getKey(symbolIndex), m_venueMap.getKey(venueIndex)};
    }

    /**
     *
     * *Index is not checked for validity!*
     *
     * @param index
     * @return
     */
    SymbolVenue getSymbolVenue(SymbolVenueIndex index) const noexcept
    {
      return getSymbolVenue(toSymbolIndex(index), toVenueIndex(index));
    }

    /**
     *
     * *Indices are not checked for validity!*
     *
     * @param symbolIndex
     * @param venueIndex
     * @return
     */
    SymbolVenueRef getSymbolVenueRef(SymbolIndex symbolIndex, VenueIndex venueIndex) const noexcept
    {
      return {m_symbolMap.getKey(symbolIndex), m_venueMap.getKey(venueIndex)};
    }

    /**
     *
     * *Index is not checked for validity!*
     *
     * @param index
     * @return
     */
    SymbolVenueRef getSymbolVenueRef(SymbolVenueIndex index) const noexcept
    {
      return getSymbolVenueRef(toSymbolIndex(index), toVenueIndex(index));
    }
    const Symbol& getSymbol(SymbolVenueIndex index) const noexcept { return m_symbolMap.getKey(toSymbolIndex(index)); }
    const Symbol& getSymbol(SymbolIndex index) const noexcept { return m_symbolMap.getKey(index); }
    const Venue& getVenue(SymbolVenueIndex index) const noexcept { return m_venueMap.getKey(toVenueIndex(index)); }
    const Venue& getVenue(VenueIndex index) const noexcept { return m_venueMap.getKey(index); }

    bool hasSymbol(const Symbol& symbol) const noexcept { return m_symbolMap.hasKey(symbol); }
    bool hasVenue(const Venue& venue) const noexcept { return m_venueMap.hasKey(venue); }
    bool hasSymbolVenue(const SymbolVenue& symbolVenue) const noexcept
    {
      return hasSymbol(symbolVenue.symbol) && hasVenue(symbolVenue.venue);
    }

    bool has(const Symbol& symbol) const noexcept { return hasSymbol(symbol); }
    bool has(const Venue& venue) const noexcept { return hasVenue(venue); }
    bool has(const SymbolVenue& symbolVenue) const noexcept { return hasSymbolVenue(symbolVenue); }

    SymbolIndex getSymbolIndex(const Symbol& symbol);
    SymbolIndex getSymbolIndexCheckWildcard(const Symbol& symbol);

    VenueIndex getVenueIndex(const Venue& venue);
    VenueIndex getVenueIndexCheckWildcard(const Venue& venue);

    SymbolVenueIndex getSymbolVenueIndex(const Symbol& symbol, const Venue& venue)
    {
      return toSymbolVenueIndex(getSymbolIndex(symbol), getVenueIndex(venue));
    }

    SymbolVenueIndex getSymbolVenueIndex(const SymbolVenue& symbolVenue)
    {
      return getSymbolVenueIndex(symbolVenue.symbol, symbolVenue.venue);
    }

    SymbolIndex getIndex(const Symbol& symbol) { return getSymbolIndex(symbol); }
    VenueIndex getIndex(const Venue& venue) { return getVenueIndex(venue); }
    SymbolVenueIndex getIndex(const SymbolVenue& symbolVenue) { return getSymbolVenueIndex(symbolVenue); }
    SymbolVenueIndex getIndex(const Symbol& symbol, const Venue& venue) { return getSymbolVenueIndex(symbol, venue); }

    void addSymbol(const Symbol& symbol) { getSymbolIndex(symbol); }
    void addVenue(const Venue& venue) { getVenueIndex(venue); }

    SymbolIndex lookupSymbolIndex(const Symbol& symbol) const;
    SymbolVenueIndex lookupSymbolVenueIndex(const Symbol& symbol, const Venue& venue) const
    {
      return toSymbolVenueIndex(lookupSymbolIndex(symbol), lookupVenueIndex(venue));
    }
    SymbolVenueIndex lookupSymbolVenueIndex(const SymbolVenue& symbolVenue) const
    {
      return lookupSymbolVenueIndex(symbolVenue.symbol, symbolVenue.venue);
    }
    VenueIndex lookupVenueIndex(const Venue& venue) const;

    SymbolIndex lookupIndex(const Symbol& symbol) const { return lookupSymbolIndex(symbol); }
    VenueIndex lookupIndex(const Venue& venue) const { return lookupVenueIndex(venue); }
    SymbolVenueIndex lookupIndex(const SymbolVenue& symbolVenue) { return lookupSymbolVenueIndex(symbolVenue); }
    SymbolVenueIndex lookupIndex(const Symbol& symbol, const Venue& venue)
    {
      return lookupSymbolVenueIndex(symbol, venue);
    }

    SymbolIndex toSymbolIndex(SymbolVenueIndex index) const noexcept { return index % m_symbolMap.getCapacity(); }

    VenueIndex toVenueIndex(SymbolVenueIndex index) const noexcept { return index / m_symbolMap.getCapacity(); }

    template <typename TKeyTraits>
    typename TKeyTraits::IndexType toIndex(SymbolVenueIndex index) const noexcept
    {
      if constexpr (std::is_same_v<TKeyTraits, SymbolTraits>)
        return toSymbolIndex(index);
      else if constexpr (std::is_same_v<TKeyTraits, VenueTraits>)
        return toVenueIndex(index);
      else if constexpr (std::is_same_v<TKeyTraits, SymbolVenueTraits>)
        return index;
      else
        static_assert(util::ALWAYS_FALSE_V<TKeyTraits>, "Unexpected type.");
    }

    SymbolVenueIndex toSymbolVenueIndex(SymbolIndex symbolIndex, VenueIndex venueIndex) const noexcept
    {
      return venueIndex * m_symbolMap.getCapacity() + symbolIndex;
    }

    SymbolVenueIndex toVenuelessSymbolVenueIndex(SymbolVenueIndex index) const
    {
      return index % m_symbolMap.getCapacity();
    }

    SymbolVenueIndex toVenuelessSymbolVenueIndex(SymbolIndex index) const { return SymbolVenueIndex(index.get()); }

    bool isVenueless(SymbolVenueIndex index) const { return index < m_symbolMap.getCapacity(); }

    bool isSet(SymbolVenueIndex index) const
    {
      return index.ok() && toSymbolIndex(index) < getSymbolCount() && toVenueIndex(index) < getVenueCount();
    }

  private:
    SymbolKeyIndexMap m_symbolMap;
    VenueKeyIndexMap m_venueMap;

    static std::string buildSymbolShmemName(const std::string_view& instance) noexcept;
    static std::string buildVenueShmemName(const std::string_view& instance) noexcept;
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
