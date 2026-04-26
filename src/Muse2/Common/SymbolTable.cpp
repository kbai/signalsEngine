#include "SymbolTable.hpp"

#include "Exception.hpp"

#include <sstream>
#include <string>
#include <string_view>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  std::string SymbolTable::buildSymbolShmemName(const std::string_view& instance) noexcept
  {
    std::stringstream ss;
    ss << "muse2-" << instance << "-sym";
    return ss.str();
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::string SymbolTable::buildVenueShmemName(const std::string_view& instance) noexcept
  {
    std::stringstream ss;
    ss << "muse2-" << instance << "-ven";
    return ss.str();
  }

  //------------------------------------------------------------------------------------------------------------------//

  SymbolTable::SymbolTable(Local, uint32_t symbolCapacity, uint32_t venueCapacity)
    : m_symbolMap(Local(), symbolCapacity), m_venueMap(Local(), venueCapacity)
  {}

  //------------------------------------------------------------------------------------------------------------------//

  SymbolTable::SymbolTable(
      SharedNew, const std::string_view& instance, uint32_t symbolCapacity, uint32_t venueCapacity, bool failIfExists)
  {
    try
    {
      m_symbolMap = SymbolKeyIndexMap(
          SharedNew(), buildSymbolShmemName(instance), SYMBOL_SHMEM_MAGIC, symbolCapacity, failIfExists);

      m_venueMap = VenueKeyIndexMap(
          SharedNew(), buildVenueShmemName(instance), VENUE_SHMEM_MAGIC, venueCapacity, failIfExists);
    }
    catch (const std::exception& ex)
    {
      RETHROW_EX(ex, SymbolTableException, "Could not create new SymbolTable '" << instance << "'.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  SymbolTable::SymbolTable(
      SharedResume, const std::string_view& instance, uint32_t symbolCapacity, uint32_t venueCapacity)
  {
    try
    {
      m_symbolMap
          = SymbolKeyIndexMap(SharedResume(), buildSymbolShmemName(instance), SYMBOL_SHMEM_MAGIC, symbolCapacity);
      m_venueMap = VenueKeyIndexMap(SharedResume(), buildVenueShmemName(instance), VENUE_SHMEM_MAGIC, venueCapacity);
    }
    catch (const std::exception& ex)
    {
      RETHROW_EX(ex, SymbolTableException, "Could not resume SymbolTable '" << instance << "'.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  SymbolTable::SymbolTable(SharedAttach, const std::string_view& instance)
  {
    try
    {
      m_symbolMap = SymbolKeyIndexMap(SharedAttach(), buildSymbolShmemName(instance), SYMBOL_SHMEM_MAGIC);
      m_venueMap = VenueKeyIndexMap(SharedAttach(), buildVenueShmemName(instance), VENUE_SHMEM_MAGIC);
    }
    catch (const std::exception& ex)
    {
      RETHROW_EX(ex, SymbolTableException, "Could not attach to SymbolTable '" << instance << "'.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  SymbolIndex SymbolTable::getSymbolIndex(const Symbol& symbol)
  {
    try
    {
      return m_symbolMap.getIndex(symbol);
    }
    catch (const std::exception& ex)
    {
      THROW_EX(SymbolTableException,
          "Cannot add any more symbols into Symbol Table - increase SymbolCapacity "
          "(current capacity: "
              << getSymbolCapacity() << ", trying to add symbol '" << symbol << "').");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  SymbolIndex SymbolTable::getSymbolIndexCheckWildcard(const Symbol& symbol)
  {
    if (symbol == SYMBOL_WILDCARD)
      return SymbolIndex::UNDEFINED;
    else
      return getSymbolIndex(symbol);
  }

  //------------------------------------------------------------------------------------------------------------------//

  VenueIndex SymbolTable::getVenueIndex(const Venue& venue)
  {
    try
    {
      return m_venueMap.getIndex(venue);
    }
    catch (const std::exception& ex)
    {
      THROW_EX(SymbolTableException,
          "Cannot add any more venues into Symbol Table - increase VenueCapacity "
          "(current capacity: "
              << getVenueCapacity() << ", trying to add venue '" << venue << "').");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  VenueIndex SymbolTable::getVenueIndexCheckWildcard(const Venue& venue)
  {
    if (venue == VENUE_WILDCARD)
      return VenueIndex::UNDEFINED;
    else
      return getVenueIndex(venue);
  }

  //------------------------------------------------------------------------------------------------------------------//

  SymbolIndex SymbolTable::lookupSymbolIndex(const Symbol& symbol) const
  {
    try
    {
      return m_symbolMap.lookupIndex(symbol);
    }
    catch (const std::exception& ex)
    {
      THROW_EX(SymbolTableException, "Symbol " << symbol << " is not in the Symbol Table.")
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  VenueIndex SymbolTable::lookupVenueIndex(const Venue& venue) const
  {
    try
    {
      return m_venueMap.lookupIndex(venue);
    }
    catch (const std::exception& ex)
    {
      THROW_EX(SymbolTableException, "Venue " << venue << " is not in the Symbol Table.")
    }
  }
}

  //------------------------------------------------------------------------------------------------------------------//
