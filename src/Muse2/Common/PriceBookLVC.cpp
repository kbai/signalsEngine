#include "PriceBookLVC.hpp"

#include "Exception.hpp"

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  std::string PriceBookLVC::buildShmemName(const std::string_view& instance)
  {
    std::stringstream ss;
    ss << "muse2-" << instance << "-book";
    return ss.str();
  }

  //------------------------------------------------------------------------------------------------------------------//

  PriceBookLVC::PriceBookLVC(Local, PriceBookLVC::Index capacity, BookSize numPriceLevels) noexcept
    : m_lvc(Local(), capacity, calcElementSize(calcHwm(numPriceLevels))),
      m_hwm(calcHwm(numPriceLevels)),
      m_lwm(numPriceLevels)
  {}

  //------------------------------------------------------------------------------------------------------------------//

  PriceBookLVC::PriceBookLVC(SharedNew, const std::string_view& instance, PriceBookLVC::Index capacity,
      BookSize numPriceLevels, bool failIfExists)
    : m_hwm(calcHwm(numPriceLevels)), m_lwm(numPriceLevels)
  {
    try
    {
      m_lvc = ShmemLVC(SharedNew(), buildShmemName(instance), MAGIC, capacity, calcElementSize(calcHwm(numPriceLevels)),
          failIfExists, {numPriceLevels, calcHwm(numPriceLevels)});
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX(ex, "Could not create Book LVC.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  PriceBookLVC::PriceBookLVC(
      SharedResume, const std::string_view& instance, PriceBookLVC::Index capacity, BookSize numPriceLevels)
    : m_hwm(calcHwm(numPriceLevels)), m_lwm(numPriceLevels)
  {
    try
    {
      m_lvc = ShmemLVC(
          SharedResume(), buildShmemName(instance), MAGIC, capacity, calcElementSize(calcHwm(numPriceLevels)), true);
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX(ex, "Could not resume Book LVC.");
    }

    auto& header = m_lvc.getClientHeader();

    if (header.hwm != m_hwm || header.lwm != m_lwm)
      throw std::runtime_error("Could not resume Book LVC - not compatible.");
  }

  //------------------------------------------------------------------------------------------------------------------//

  PriceBookLVC::PriceBookLVC(SharedAttach, const std::string_view& instance)
  {
    try
    {
      m_lvc = ShmemLVC(SharedAttach(), buildShmemName(instance), MAGIC);
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX(ex, "Could not attach to Book LVC.");
    }

    auto& header = m_lvc.getClientHeader();

    m_hwm = header.hwm;
    m_lwm = header.lwm;
  }

  //------------------------------------------------------------------------------------------------------------------//

  PriceBookLVC::PriceBookLVC(PriceBookLVC&& o) noexcept : m_lvc(std::move(o.m_lvc)), m_hwm(o.m_hwm), m_lwm(o.m_lwm) {}

  //------------------------------------------------------------------------------------------------------------------//

  PriceBookLVC& PriceBookLVC::operator=(PriceBookLVC&& o) noexcept
  {
    m_lvc = std::move(o.m_lvc);
    m_hwm = o.m_hwm;
    m_lwm = o.m_lwm;
    return *this;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::tuple<NanoTimestamp&, TStatus&, BookSize&, gsl::span<PriceLevelWithOrders>, BookSize&,
      gsl::span<PriceLevelWithOrders>>
  PriceBookLVC::getBookMem(SymbolVenueIndex index) noexcept
  {
    assert(isInitialized());
    auto elemPtr = reinterpret_cast<Element*>(m_lvc.getObjMem(index)); // NOLINT
    return {elemPtr->bookInfo.exchTime, elemPtr->bookInfo.tstatus, elemPtr->bidSize, {getBids(elemPtr), m_hwm},
        elemPtr->askSize, {getAsks(elemPtr), m_hwm}};
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool PriceBookLVC::getBook(SymbolVenueIndex symbolIndex, BookInfo& bookInfo, PriceLevel bids[], PriceLevel asks[],
      BookSize& bidLevels, BookSize& askLevels) const noexcept
  {
    assert(isInitialized());

    return m_lvc.read(
        symbolIndex, [&](const std::byte* mem) noexcept {
          auto elemPtr = reinterpret_cast<const Element*>(mem); // NOLINT

          bookInfo = elemPtr->bookInfo;

          BookSize curLevels = elemPtr->bidSize;
          bidLevels = std::min(m_lwm, std::min(bidLevels, curLevels));
          auto elemBids = getBids(elemPtr);

          for (BookSize i = 0; i < bidLevels; i++)
            std::memcpy(bids + i, &static_cast<const PriceLevel&>(elemBids[i]), sizeof(PriceLevel));

          curLevels = elemPtr->askSize;
          askLevels = std::min(m_lwm, std::min(askLevels, curLevels));
          auto elemAsks = getAsks(elemPtr);

          for (BookSize i = 0; i < askLevels; i++)
            std::memcpy(asks + i, &static_cast<const PriceLevel&>(elemAsks[i]), sizeof(PriceLevel));
        });
  }
}

  //------------------------------------------------------------------------------------------------------------------//
