#pragma once

#include "MarketData.hpp"

#include <Muse2/Util/ArenaMem.hpp>
#include <Muse2/Util/IntrusiveList.hpp>
#include <Muse2/Util/Misc.hpp>
#include <Muse2/Util/Opt.hpp>
#include <Muse2/Util/SpinMutex.hpp>

#include <gsl/gsl>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <type_traits>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  struct PriceLevelNode : public util::IntrusiveList<PriceLevelNode>::Hooks, public PriceLevelWithOrders
  {
    explicit PriceLevelNode(Price price) : PriceLevelWithOrders(price) {}
    explicit PriceLevelNode(PriceLevelWithOrders&& pl) : PriceLevelWithOrders(std::move(pl)) {}
  };

  template <typename TAllocator>
  class PriceBookSideT
  {
    static_assert(std::is_same_v<typename TAllocator::value_type, PriceLevelNode>);

  private:
    using PLList = util::IntrusiveList<PriceLevelNode>;

  public:
    class ConstIterator
    {
    public:
      ConstIterator() = default;

      const PriceLevelWithOrders& operator*() noexcept
      {
        if (m_topLevelsPtr != m_topLevelsEndPtr)
          return *m_topLevelsPtr;
        else
          return *m_bottomLevelsItr;
      }

      const PriceLevelWithOrders* operator->() noexcept { return &operator*(); }

      void operator++() noexcept
      {
        if (m_topLevelsPtr != m_topLevelsEndPtr)
          ++m_topLevelsPtr;
        else
          ++m_bottomLevelsItr;
      }

      bool operator==(const ConstIterator& o) const noexcept
      {
        return m_topLevelsPtr == o.m_topLevelsPtr && m_bottomLevelsItr == o.m_bottomLevelsItr;
      }

      bool operator!=(const ConstIterator& o) const noexcept { return !operator==(o); }

    private:
      ConstIterator(PriceLevelWithOrders* topLevelsPtr, PriceLevelWithOrders* topLevelsEndPtr,
          PLList::ConstIterator bottomLevelsItr)
        : m_topLevelsPtr(topLevelsPtr), m_topLevelsEndPtr(topLevelsEndPtr), m_bottomLevelsItr(bottomLevelsItr)
      {}

      PriceLevelWithOrders* m_topLevelsPtr = nullptr;
      PriceLevelWithOrders* m_topLevelsEndPtr = nullptr;
      PLList::ConstIterator m_bottomLevelsItr;

      friend class PriceBookSideT;
    };

    PriceBookSideT() = default;

    PriceBookSideT(BookSide bookSide, gsl::span<PriceLevelWithOrders> topBookMem, BookSize& topBookSize,
        BookSize lowWaterMark, TAllocator allocator)
      : m_allocator(std::move(allocator)),
        m_lwm(lowWaterMark),
        m_hwm(topBookMem.size()),
        m_bookSide(bookSide),
        m_topLevels(topBookMem.data()),
        m_topSizePtr(&topBookSize),
        m_bottomSize(0)
    {
      assert(m_lwm < m_hwm);
      *m_topSizePtr = 0;
    }

    PriceBookSideT(const PriceBookSideT& o) = delete;

    PriceBookSideT(PriceBookSideT&& o) noexcept
      : m_allocator(std::move(o.m_allocator)),
        m_lwm(o.m_lwm),
        m_hwm(o.m_hwm),
        m_bookSide(o.m_bookSide),
        m_topLevels(o.m_topLevels),
        m_topSizePtr(o.m_topSizePtr),
        m_bottomLevels(std::move(o.m_bottomLevels)),
        m_bottomSize(o.m_bottomSize)
    {
      o.m_topLevels = nullptr;
    }

    //----------------------------------------------------------------------------------------------------------------//

    ~PriceBookSideT()
    {
      if (isInitialized())
      {
        auto topSize = *m_topSizePtr;

        for (BookSize i = 0; i < topSize; i++)
          m_topLevels[i].orders.clear();

        while (!m_bottomLevels.empty())
        {
          auto& pl = m_bottomLevels.front();
          pl.orders.clear();
          m_bottomLevels.popFront();
          deletePriceLevelNode(&pl);
        }

        *m_topSizePtr = 0;
        m_bottomSize = 0;
      }
    }

    //----------------------------------------------------------------------------------------------------------------//

    PriceBookSideT& operator=(const PriceBookSideT& o) = delete;

    //----------------------------------------------------------------------------------------------------------------//

    PriceBookSideT& operator=(PriceBookSideT&& o) noexcept
    {
      if (this != &o)
      {
        this->~PriceBookSideT();

        m_allocator = o.m_allocator;
        m_lwm = o.m_lwm;
        m_hwm = o.m_hwm;
        m_bookSide = o.m_bookSide;
        m_topLevels = o.m_topLevels;
        o.m_topLevels = nullptr;
        m_topSizePtr = o.m_topSizePtr;
        m_bottomLevels = std::move(o.m_bottomLevels);
        m_bottomSize = o.m_bottomSize;
      }

      return *this;
    }

    //----------------------------------------------------------------------------------------------------------------//

    bool isInitialized() const { return m_topLevels != nullptr; }

    //----------------------------------------------------------------------------------------------------------------//

    ConstIterator begin() const noexcept { return {m_topLevels, m_topLevels + *m_topSizePtr, m_bottomLevels.cbegin()}; }

    //----------------------------------------------------------------------------------------------------------------//

    ConstIterator end() const noexcept
    {
      auto endPtr = m_topLevels + *m_topSizePtr;
      return {endPtr, endPtr, m_bottomLevels.cend()};
    }

    //----------------------------------------------------------------------------------------------------------------//

    ConstIterator cbegin() const noexcept { return begin(); }
    ConstIterator cend() const noexcept { return end(); }

    //----------------------------------------------------------------------------------------------------------------//

    bool empty() const
    {
      assert(isInitialized());
      return *m_topSizePtr == 0;
    }

    //----------------------------------------------------------------------------------------------------------------//

    BookSize size() const
    {
      assert(isInitialized());
      return *m_topSizePtr + m_bottomSize;
    };

    //----------------------------------------------------------------------------------------------------------------//

    BookSize getHighWaterMark() const { return m_hwm; }
    BookSize getLowWaterMark() const { return m_lwm; }

    //----------------------------------------------------------------------------------------------------------------//

    PriceLevelWithOrders& front()
    {
      assert(isInitialized());
      return m_topLevels[0];
    }

    //----------------------------------------------------------------------------------------------------------------//


    const PriceLevelWithOrders& front() const
    {
      assert(isInitialized());
      return m_topLevels[0];
    }

    //----------------------------------------------------------------------------------------------------------------//

    template <typename TFunc>
    void forEach(TFunc func) const
    {
      auto topSize = *m_topSizePtr;
      for (BookSize i = 0; i < topSize; i++)
        func(m_topLevels[i]);

      m_bottomLevels.forEach(func);
    }

    //----------------------------------------------------------------------------------------------------------------//

    BookSide getBookSide() const { return m_bookSide; }

    //----------------------------------------------------------------------------------------------------------------//
    // Price Level API
    //----------------------------------------------------------------------------------------------------------------//

    const PriceLevelWithOrders& setTopLevel(NanoTimestamp exchTime, Price price, Size size, OrderCount orderCount)
    {
      assert(isInitialized());

      auto plPtr = new (m_topLevels + 0) PriceLevelWithOrders(price); // NOLINT(cppcoreguidelines-owning-memory)

      plPtr->exchTime = exchTime;
      plPtr->size = size;
      plPtr->orderCount = orderCount;

      if (*m_topSizePtr == 0)
        *m_topSizePtr = 1;

      return *plPtr;
    }

    //----------------------------------------------------------------------------------------------------------------//

    std::tuple<const PriceLevelWithOrders&, BookSize, Size, bool> setPriceLevel(
        NanoTimestamp exchTime, Price price, Size size, OrderCount orderCount)
    {
      auto result = findOrAddPriceLevel(price);

      auto& pl = std::get<PriceLevelWithOrders&>(result);
      Size originalSize = pl.size;
      pl.exchTime = exchTime;
      pl.size = size;
      pl.orderCount = orderCount;

      return {pl, std::get<1>(result), originalSize, std::get<2>(result)};
    }

    //----------------------------------------------------------------------------------------------------------------//

    std::tuple<BookSize,Size> removePriceLevel(Price price)
    {
      assert(isInitialized());

      Size originalSize(0);

      auto [plPtr, level] = findPriceLevel(price);

      if (_likely(plPtr)){
        originalSize = plPtr->size;
        removePriceLevel(*plPtr);
      }

      return std::make_tuple(level, originalSize);
    }

    //----------------------------------------------------------------------------------------------------------------//
    // Order API
    //----------------------------------------------------------------------------------------------------------------//

    std::tuple<const PriceLevelWithOrders&, BookSize, bool> addOrder(OrderLink& order)
    {
      assert(order.size);
      assert(!order.isLinked());
      assert(order.side == m_bookSide);

      auto result = findOrAddPriceLevel(order.price);

      auto& pl = std::get<PriceLevelWithOrders&>(result);

      pl.orders.pushBack(order);

      pl.exchTime = order.exchTime;
      pl.size += order.size;
      ++pl.orderCount;

      return result;
    }

    //----------------------------------------------------------------------------------------------------------------//

    std::tuple<const PriceLevelWithOrders*, BookSize> updateOrder(
        OrderLink& order, NanoTimestamp exchTime, Size newSize)
    {
      assert(newSize != 0);
      assert(order.isLinked());

      auto [plPtr, level] = findPriceLevel(order.price);

      if (_likely(plPtr))
      {
        plPtr->exchTime = exchTime;

        if (newSize > order.size)
        {
          plPtr->size += (newSize - order.size);
        }
        else
        {
          Size diff = order.size - newSize;
          assert(plPtr->size > diff);
          plPtr->size -= diff;
        }

        order.exchTime = exchTime;
        order.size = newSize;
      }

      return {plPtr, level};
    }

    //----------------------------------------------------------------------------------------------------------------//

    std::tuple<const PriceLevelWithOrders*, BookSize> removeOrder(OrderLink& order, NanoTimestamp exchTime)
    {
      assert(order.isLinked());

      auto [plPtr, level] = findPriceLevel(order.price);

      if (_likely(plPtr))
      {
        plPtr->exchTime = exchTime;
        plPtr->size -= order.size;
        --plPtr->orderCount;

        plPtr->orders.unlink(order);

        order.exchTime = exchTime;
        order.size = 0;

        if (plPtr->size == 0)
        {
          assert(plPtr->orders.empty());
          removePriceLevel(*plPtr);

          return {nullptr, level};
        }
      }

      return {plPtr, level};
    }

    //----------------------------------------------------------------------------------------------------------------//

    template <typename TOrderDeleter>
    void clear(TOrderDeleter orderDeleter)
    {
      assert(isInitialized());

      auto topSize = *m_topSizePtr;

      for (BookSize i = 0; i < topSize; i++)
      {
        auto& pl = m_topLevels[i];

        while (!pl.orders.empty())
        {
          auto& order = pl.orders.front();
          pl.orders.popFront();
          orderDeleter(order);
        }
      }

      while (!m_bottomLevels.empty())
      {
        auto& pl = m_bottomLevels.front();

        while (!pl.orders.empty())
        {
          auto& order = pl.orders.front();
          pl.orders.popFront();
          orderDeleter(order);
        }

        m_bottomLevels.popFront();

        deletePriceLevelNode(&pl);
      }

      *m_topSizePtr = 0;
      m_bottomSize = 0;
    }

    //----------------------------------------------------------------------------------------------------------------//

  private:
    TAllocator m_allocator;
    BookSize m_lwm;
    BookSize m_hwm;
    BookSide m_bookSide;
    PriceLevelWithOrders* m_topLevels = nullptr;
    BookSize* m_topSizePtr;

    PLList m_bottomLevels;
    BookSize m_bottomSize;

    bool isLess(Price price1, Price price2) const
    {
      return m_bookSide == BookSide::BID ? (price1 > price2) : (price1 < price2);
    }

    //----------------------------------------------------------------------------------------------------------------//

    /**
     *
     * @param price
     *
     * @return {reference to the price level, price level index, was level added?}
     */
    std::tuple<PriceLevelWithOrders&, BookSize, bool> findOrAddPriceLevel(Price price)
    {
      assert(isInitialized());

      BookSize topSize = *m_topSizePtr;

      if (m_bottomSize == 0 || isLess(price, m_bottomLevels.front().price))
      {
        auto plPtr = std::lower_bound(m_topLevels + 0, m_topLevels + topSize, price,
            [this](const auto& pl, auto px) { return isLess(pl.price, px); });

        if (plPtr != m_topLevels + topSize)
        {
          // *** Level will be in the top array ***

          if (plPtr->price != price)
          {
            // *** New level ***

            // See if we need to push last PL in array to the list
            if (topSize == m_hwm)
            {
              PriceLevelNode* nodePtr = m_allocator.allocate(1);
              new (nodePtr) PriceLevelNode(std::move(m_topLevels[m_hwm - 1]));
              m_bottomLevels.pushFront(*nodePtr);

              --(*m_topSizePtr);
              m_bottomSize++;
            }

            // NOLINTNEXTLINE
            std::memmove(reinterpret_cast<void*>(plPtr + 1), plPtr,
                sizeof(PriceLevelWithOrders) * (*m_topSizePtr - (plPtr - m_topLevels)));
            ++(*m_topSizePtr);

            new (plPtr) PriceLevelWithOrders(price);

            return {*plPtr, plPtr - m_topLevels, true};
          }
          else
          {
            return {*plPtr, plPtr - m_topLevels, false};
          }
        }
        else
        {
          // *** New level past the end ***

          if (topSize < m_hwm)
          {
            // *** New level in the top array ***
            ++(*m_topSizePtr);
            new (plPtr) PriceLevelWithOrders(price);
            return {*plPtr, plPtr - m_topLevels, true};
          }
          else
          {
            // *** New level in the beginning of bottom list ***
            PriceLevelNode* nodePtr = m_allocator.allocate(1);
            new (nodePtr) PriceLevelNode(price);
            m_bottomLevels.pushFront(*nodePtr);
            m_bottomSize++;
            return {*nodePtr, topSize, true};
          }
        }
      }
      else
      {
        // *** Level will be in the bottom list ***

        auto [itr, index] = findBottomLevel(price);

        /*std::size_t listIndex;
        auto itr = m_bottomLevels.lowerBound(
            price, [this](const auto& pl, auto price) { return isLess(pl.price, price); }, listIndex);*/

        if (itr != m_bottomLevels.end() && itr->price == price)
        {
          return {*itr, index + topSize, false};
        }
        else
        {
          PriceLevelNode* nodePtr = m_allocator.allocate(1);
          new (nodePtr) PriceLevelNode(price);
          m_bottomLevels.insert(itr, *nodePtr);
          m_bottomSize++;
          return {*nodePtr, index + topSize, true};
        }
      }
    }

    std::tuple<PriceLevelWithOrders*, BookSize> findPriceLevel(Price price)
    {
      BookSize topSize = *m_topSizePtr;

      auto plPtr = std::lower_bound(m_topLevels + 0, m_topLevels + topSize, price,
          [this](const auto& pl, auto px) { return isLess(pl.price, px); });

      if (plPtr < m_topLevels + topSize)
      {
        if (plPtr->price == price)
          return {plPtr, plPtr - m_topLevels};
        else
          return {nullptr, INVALID_PRICE_LEVEL};
      }
      else
      {
        auto [itr, index] = findBottomLevel(price);

        if (itr != m_bottomLevels.end() && itr->price == price)
          return {&*itr, topSize + index};
        else
          return {nullptr, INVALID_PRICE_LEVEL};
      }
    }

    std::tuple<typename PLList::Iterator, BookSize> findBottomLevel(Price price)
    {
      BookSize index = 0;

      auto itr = std::find_if(m_bottomLevels.begin(), m_bottomLevels.end(), [&index, price, this](auto& pl) {
        if (!isLess(pl.price, price))
        {
          return true;
        }
        else
        {
          ++index;
          return false;
        }
      });

      return {itr, index};
    }

    void removePriceLevel(PriceLevelWithOrders& pl)
    {
      if (&pl >= m_topLevels && &pl < m_topLevels + m_hwm)
      {
        removePriceLevelFromTopLevels(pl);
      }
      else
      {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-static-cast-downcast)
        removePriceLevelFromBottomLevels(static_cast<PriceLevelNode&>(pl));
      }
    }

    void removePriceLevelFromTopLevels(PriceLevelWithOrders& pl)
    {
      --(*m_topSizePtr);

      std::memmove(                              // NOLINT(bugprone-undefined-memory-manipulation)
          reinterpret_cast<void*>(&pl), &pl + 1, // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
          sizeof(PriceLevelWithOrders) * (*m_topSizePtr - (&pl - m_topLevels)));

      if (*m_topSizePtr < m_lwm && m_bottomSize > 0)
      {
        auto& firstBottomPl = m_bottomLevels.front();
        new (m_topLevels + *m_topSizePtr) PriceLevelWithOrders(std::move(firstBottomPl));
        ++(*m_topSizePtr);
        m_bottomLevels.popFront();
        m_bottomSize--;
        deletePriceLevelNode(&firstBottomPl);
      }
    }

    void removePriceLevelFromBottomLevels(PriceLevelNode& pl)
    {
      m_bottomLevels.unlink(pl);
      m_bottomSize--;
      deletePriceLevelNode(&pl);
    }

    void deletePriceLevelNode(PriceLevelNode* p)
    {
      p->~PriceLevelNode();
      m_allocator.deallocate(p, 1);
    }
  };

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TBookLVCHandle, typename TAllocator>
  class PriceBookT
  {
  public:
    using PriceBookSide = PriceBookSideT<TAllocator>;

    PriceBookT() = default;

    PriceBookT(NanoTimestamp& exchTime, TStatus& tstatus, BookSize& bidTopSize,
        gsl::span<PriceLevelWithOrders> bidTopBook, BookSize& askTopSize, gsl::span<PriceLevelWithOrders> askTopBook,
        BookSize lowWaterMark, TBookLVCHandle lvcHandle, const TAllocator& allocator = TAllocator())
      : m_exchTimePtr(&exchTime),
        m_tstatusPtr(&tstatus),
        m_bids(BookSide::BID, bidTopBook, bidTopSize, lowWaterMark, allocator),
        m_asks(BookSide::ASK, askTopBook, askTopSize, lowWaterMark, allocator),
        m_lvcHandle(lvcHandle)
    {
      assert(bidTopBook.size() == askTopBook.size());
      *m_tstatusPtr = TStatus(0);
    }

    PriceBookT(const PriceBookT&) = delete;

    PriceBookT(PriceBookT&& o) noexcept
      : m_seqNo(std::move(o.m_seqNo)),
        m_exchTimePtr(std::move(o.m_exchTimePtr)),
        m_tstatusPtr(std::move(o.m_tstatusPtr)),
        m_bids(std::move(o.m_bids)),
        m_asks(std::move(o.m_asks)),
        m_lvcHandle(std::move(o.m_lvcHandle))
    {}

    ~PriceBookT() = default;

    PriceBookT& operator=(const PriceBookT&) = delete;

    PriceBookT& operator=(PriceBookT&& o) noexcept
    {
      if (this != &o)
      {
        this->~PriceBookT();

        m_seqNo = std::move(o.m_seqNo);
        m_exchTimePtr = std::move(o.m_exchTimePtr);
        m_tstatusPtr = std::move(o.m_tstatusPtr);
        m_bids = std::move(o.m_bids);
        m_asks = std::move(o.m_asks);
        m_lvcHandle = std::move(o.m_lvcHandle);
      }

      return *this;
    }

    //----------------------------------------------------------------------------------------------------------------//
    // Read interface
    //----------------------------------------------------------------------------------------------------------------//

    void lock_shared() const { m_mutex.lock(); } // NOLINT(readability-identifier-naming)

    void unlock_shared() const { m_mutex.unlock(); } // NOLINT(readability-identifier-naming)

    template <BookSide BOOK_SIDE>
    const PriceBookSide& get() const
    {
      static_assert(BOOK_SIDE == BookSide::BID || BOOK_SIDE == BookSide::ASK, "Invalid BOOK_SIDE.");

      if constexpr (BOOK_SIDE == BookSide::BID)
        return m_bids;
      else if constexpr (BOOK_SIDE == BookSide::ASK)
        return m_asks;
    }

    const PriceBookSide& get(BookSide bookSide) const
    {
      switch (bookSide)
      {
        case BookSide::BID: return m_bids;
        case BookSide::ASK: return m_asks;
        default: assert(0); abort();
      }
    }

    //----------------------------------------------------------------------------------------------------------------//
    // Write interface
    //----------------------------------------------------------------------------------------------------------------//

    bool isLocked() const { return m_isLocked; }

    void lock()
    {
      m_mutex.lock();
      m_lvcHandle.lock();
      m_isLocked = true;

      m_topChangedLevel = INVALID_PRICE_LEVEL;

      ++m_seqNo;
    }

    void unlock()
    {
      if (m_topChangedLevel < m_bids.getLowWaterMark())
        m_lvcHandle.incrementSeqNo();

      m_lvcHandle.setFilled(true);

      m_isLocked = false;
      m_lvcHandle.unlock();
      m_mutex.unlock();
    }

    //----------------------------------------------------------------------------------------------------------------//
    // Misc.
    //----------------------------------------------------------------------------------------------------------------//

    BookSize getTrackLevels() const { return m_bids.getLowWaterMark(); }
    PriceBookSeqNo getSeqNo() const { return m_seqNo; }
    PriceBookSeqNo getTrackLevelsSeqNo() const { return m_lvcHandle.getSeqNo(); }
    NanoTimestamp getExchTime() const { return *m_exchTimePtr; }

    void setTStatus(const TStatus& tstatus) { *m_tstatusPtr = tstatus; }
    TStatus& getTStatus() { return *m_tstatusPtr; }
    const TStatus& getTStatus() const { return *m_tstatusPtr; }

    //bool isLvcChanged() const { return m_topChangedLevel < m_bids.getLowWaterMark(); }
    //auto getLvcSeqNo() const { return m_lvcHandle.getSeqNo(); }
    BookSize getTopChangedLevel() const { return m_topChangedLevel; }
    bool haveTrackLevelsChanged() const { return getTopChangedLevel() < getTrackLevels(); }

    //----------------------------------------------------------------------------------------------------------------//
    // Price Level API
    //----------------------------------------------------------------------------------------------------------------//

    const PriceLevel& setTopLevel(
        BookSide bookSide, NanoTimestamp exchTime, Price price, Size size, OrderCount orderCount)
    {
      m_topChangedLevel = 0;
      return getw(bookSide).setTopLevel(exchTime, price, size, orderCount);
    }

    std::tuple<const PriceLevelWithOrders&, BookSize, Size, bool> setPriceLevel(
        BookSide side, NanoTimestamp exchTime, Price price, Size size, OrderCount orderCount)
    {
      auto result = getw(side).setPriceLevel(exchTime, price, size, orderCount);
      m_topChangedLevel = std::min(m_topChangedLevel, std::get<1>(result));
      *m_exchTimePtr = exchTime;
      return result;
    }

    std::tuple<BookSize, Size> removePriceLevel(BookSide bookSide, NanoTimestamp exchTime, Price price)
    {
      auto levelSize = (getw(bookSide).removePriceLevel(price));
      m_topChangedLevel = std::min(m_topChangedLevel, std::get<0>(levelSize));
      *m_exchTimePtr = exchTime;
      return levelSize;
    }

    //----------------------------------------------------------------------------------------------------------------//
    // Order API
    //----------------------------------------------------------------------------------------------------------------//

    std::tuple<const PriceLevelWithOrders&, BookSize, bool> addOrder(OrderLink& order)
    {
      auto result = getw(order.side).addOrder(order);
      m_topChangedLevel = std::min(m_topChangedLevel, std::get<BookSize>(result));
      *m_exchTimePtr = order.exchTime;
      return result;
    }

    std::tuple<const PriceLevelWithOrders*, BookSize> updateOrder(
        OrderLink& order, NanoTimestamp exchTime, Size newSize)
    {
      auto result = getw(order.side).updateOrder(order, exchTime, newSize);
      m_topChangedLevel = std::min(m_topChangedLevel, std::get<BookSize>(result));
      *m_exchTimePtr = exchTime;
      return result;
    }

    std::tuple<const PriceLevelWithOrders*, BookSize> removeOrder(OrderLink& order, NanoTimestamp exchTime)
    {
      auto result = getw(order.side).removeOrder(order, exchTime);
      m_topChangedLevel = std::min(m_topChangedLevel, std::get<BookSize>(result));
      *m_exchTimePtr = exchTime;
      return result;
    }

    template <BookSide BOOK_SIDE, typename TOrderDeleter>
    void clear(TOrderDeleter orderDeleter, NanoTimestamp exchTime)
    {
      getw<BOOK_SIDE>().template clear<TOrderDeleter>(orderDeleter);
      m_topChangedLevel = 0;
      *m_exchTimePtr = exchTime;
    }

    template <typename TOrderDeleter>
    void clear(BookSide bookSide, TOrderDeleter orderDeleter, NanoTimestamp exchTime)
    {
      getw(bookSide).template clear<TOrderDeleter>(orderDeleter);
      m_topChangedLevel = 0;
      *m_exchTimePtr = exchTime;
    }

    template <typename TOrderDeleter>
    void clear(TOrderDeleter orderDeleter, NanoTimestamp exchTime)
    {
      getw<BookSide::BID>().template clear<TOrderDeleter>(orderDeleter);
      getw<BookSide::ASK>().template clear<TOrderDeleter>(orderDeleter);
      *m_exchTimePtr = exchTime;
      *m_exchTimePtr = exchTime;
    }

    //----------------------------------------------------------------------------------------------------------------//

  private:
    mutable util::SpinMutex m_mutex;
    bool m_isLocked = false; // Is write locked?
    PriceBookSeqNo m_seqNo = 0;
    NanoTimestamp* m_exchTimePtr;
    TStatus* m_tstatusPtr;
    PriceBookSide m_bids;
    PriceBookSide m_asks;
    TBookLVCHandle m_lvcHandle;

    // State when modifying book
    BookSize m_topChangedLevel = 0;

    template <BookSide BOOK_SIDE>
    PriceBookSide& getw()
    {
      static_assert(BOOK_SIDE == BookSide::BID || BOOK_SIDE == BookSide::ASK, "Invalid BOOK_SIDE.");

      if constexpr (BOOK_SIDE == BookSide::BID)
        return m_bids;
      else if constexpr (BOOK_SIDE == BookSide::ASK)
        return m_asks;
    }

    PriceBookSide& getw(BookSide bookSide)
    {
      switch (bookSide)
      {
        case BookSide::BID: return m_bids;
        case BookSide::ASK: return m_asks;
        default: assert(0); abort();
      }
    }
  };

  //------------------------------------------------------------------------------------------------------------------//
} // namespace muse2
