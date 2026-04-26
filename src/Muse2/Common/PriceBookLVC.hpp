#pragma once

#include "MarketData.hpp"
#include "SymbolTypes.hpp"

#include <Muse2/Util/ShmemLVC.hpp>

#include <gsl/gsl>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  using util::Local, util::SharedNew, util::SharedResume, util::SharedAttach;

  class PriceBookLVC
  {
  public:
    static constexpr uint64_t MAGIC = 0x32abab8809fccf8a;
    static std::string buildShmemName(const std::string_view& instance);

    struct BookInfo
    {
      PriceBookSeqNo seqNo;
      NanoTimestamp exchTime;
      TStatus tstatus;
    };

  private:
    struct Header
    {
      BookSize lwm;
      BookSize hwm;
    };

    struct Element
    {
      BookInfo bookInfo;
      BookSize bidSize;
      BookSize askSize;
      alignas(PriceLevelWithOrders) std::byte levels[];
    };

    using ShmemLVC = util::ShmemLVC<alignof(Element), Header>;

  public:
    using Index = ShmemLVC::Index;

    class WriteHandle
    {
    public:
      WriteHandle() = default;
      WriteHandle(const WriteHandle&) = default;
      WriteHandle(WriteHandle&&) = default;
      ~WriteHandle() = default;

      WriteHandle& operator=(const WriteHandle&) = default;
      WriteHandle& operator=(WriteHandle&&) = default;

      void lock() { m_handle.lock(); }

      void unlock() { m_handle.unlock(); }

      PriceBookSeqNo incrementSeqNo()
      {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return ++(reinterpret_cast<Element*>(m_handle.getObjMem())->bookInfo.seqNo);
      }

      PriceBookSeqNo getSeqNo() const
      {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return reinterpret_cast<const Element*>(m_handle.getObjMem())->bookInfo.seqNo;
      }

      void setFilled(bool filled) { m_handle.setFilled(filled); }

    private:
      explicit WriteHandle(ShmemLVC::WriteHandle handle) : m_handle(handle) {}

      ShmemLVC::WriteHandle m_handle;

      friend class PriceBookLVC;
    };

    PriceBookLVC() = default;
    PriceBookLVC(Local, PriceBookLVC::Index capacity, BookSize numPriceLevels) noexcept;
    PriceBookLVC(SharedNew, const std::string_view& instance, PriceBookLVC::Index capacity, BookSize numPriceLevels,
        bool failIfExists);
    PriceBookLVC(SharedResume, const std::string_view& instance, PriceBookLVC::Index capacity, BookSize numPriceLevels);
    PriceBookLVC(SharedAttach, const std::string_view& instance);
    PriceBookLVC(const PriceBookLVC&) = delete;
    PriceBookLVC(PriceBookLVC&&) noexcept;
    ~PriceBookLVC() = default;

    PriceBookLVC& operator=(const PriceBookLVC&) = delete;
    PriceBookLVC& operator=(PriceBookLVC&&) noexcept;

    bool isInitialized() const { return m_lvc.isInitialized(); }

    bool getBook(SymbolVenueIndex index, BookInfo& bookInfo, PriceLevel bids[], PriceLevel asks[], BookSize& bidLevels,
        BookSize& askLevels) const noexcept;

    WriteHandle getWriteHandle(SymbolVenueIndex index) noexcept { return WriteHandle(m_lvc.getWriteHandle(index)); }

    std::tuple<NanoTimestamp&, TStatus&, BookSize&, gsl::span<PriceLevelWithOrders>, BookSize&,
        gsl::span<PriceLevelWithOrders>>
    getBookMem(SymbolVenueIndex index) noexcept;

    BookSize getLwm() const noexcept
    {
      assert(isInitialized());
      return m_lwm;
    }

    BookSize getHwm() const noexcept
    {
      assert(isInitialized());
      return m_hwm;
    }

    BookSize getMaxLevels() const noexcept { return getLwm(); }

  private:
    ShmemLVC m_lvc;
    BookSize m_hwm;
    BookSize m_lwm;

    static BookSize calcHwm(BookSize numPriceLevels) { return numPriceLevels + 6; }

    static BookSize calcElementSize(BookSize hwm) { return sizeof(Element) + sizeof(PriceLevelWithOrders) * hwm * 2; }

    PriceLevelWithOrders* getBids(Element* elemPtr)
    {
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      return reinterpret_cast<PriceLevelWithOrders*>(elemPtr->levels);
    }
    const PriceLevelWithOrders* getBids(const Element* elemPtr) const
    {
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      return reinterpret_cast<const PriceLevelWithOrders*>(elemPtr->levels); // NOLINT
    }
    PriceLevelWithOrders* getAsks(Element* elemPtr) { return getBids(elemPtr) + m_hwm; }
    const PriceLevelWithOrders* getAsks(const Element* elemPtr) const { return getBids(elemPtr) + m_hwm; }
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
