#pragma once

#include "DateTime.hpp"
#include "SymbolTypes.hpp"
#include "TradeQual.hpp"
#include "TradingState.hpp"

#include <Muse2/Util/ArithmeticTypeWrapper.hpp>
#include <Muse2/Util/IntrusiveList.hpp>

#include <cmath>
#include <cstdlib>
#include <array>
#include <string>
namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  struct PriceTraits
  {
    using ValueType = double;
    static constexpr ValueType UNDEFINED_VALUE = std::numeric_limits<ValueType>::max();
  };

  using Price = util::ArithmeticTypeWrapper<PriceTraits>;

  using Size = uint32_t;
  using OrderCount = uint32_t;
  using TradeID = uint64_t;

  constexpr Size INVALID_SIZE = std::numeric_limits<Size>::max();

  enum class BookSide : uint8_t
  {
    BID = 0,
    ASK = 1,
    UNKNOWN = 2
  };

  using BookSize = uint32_t;

  constexpr BookSize INVALID_PRICE_LEVEL = std::numeric_limits<BookSize>::max();

  struct PriceSize
  {
    PriceSize() = default;
    PriceSize(Price price, Size size, OrderCount orderCount) : price(price), size(size), orderCount(orderCount) {}
    Price price = Price::UNDEFINED;
    Size size = 0;
    OrderCount orderCount = 0;
  };

  inline bool operator==(const PriceSize& ps1, const PriceSize& ps2)
  {
    return ps1.price == ps2.price && ps1.size == ps2.size && ps1.orderCount == ps2.orderCount;
  }

  struct PriceLevel
  {
    PriceLevel() = default;
    explicit PriceLevel(Price price) : price(price) {}
    PriceLevel(NanoTimestamp exchTime, Price price, Size size, OrderCount orderCount)
      : exchTime(exchTime), price(price), size(size), orderCount(orderCount)
    {}

    NanoTimestamp exchTime;
    Price price = Price::UNDEFINED;
    Size size = 0;
    OrderCount orderCount = 0;
  };

  inline bool operator==(const PriceLevel& pl1, const PriceLevel& pl2)
  {
    return pl1.exchTime == pl2.exchTime && pl1.price == pl2.price && pl1.size == pl2.size
        && pl1.orderCount == pl2.orderCount;
  }

  struct VenueSize
  {
    Size size = 0;
    OrderCount orderCount = 0;
  };

  template <uint32_t VENUE_COUNT>
  struct ConsPriceLevelT : public PriceLevel
  {
    using VenueSizes = std::array<VenueSize, VENUE_COUNT>;

    ConsPriceLevelT() = default;
    explicit ConsPriceLevelT(Price price) : PriceLevel(price) {}

    VenueSizes venueSizes;
  };

  constexpr uint32_t MAX_FUNGIBLE_VENUE_COUNT = 16;

  using Quantity = double;
  
  enum class OrderStatus: uint8_t
  {
    Unknown = 0,
    PendingNew = 1,
    New = 1<<1,
    PartialFilled = 1<<2,
    PendingCancel = 1<<3,
    Canceled = 1<<4,
    Filled = 1<<5,
    Expired = 1<<6,
    Rejected = 1<<7,
    IsTerminal = Canceled | Filled | Expired | Rejected
  };


  enum class Side: uint8_t
  {
    BUY,
    SELL,
    SHORT_SELL,
    UNKNOWN
  };


  struct OrderStringIDTraits
  {
    static constexpr std::size_t MAX_LEN = 15;
  };

  using OrderID = StringID<OrderStringIDTraits>;

  struct TradingOrder
  {
      NanoTimestamp exchTime; 
      OrderID orderId;
      uint64_t exchOid;
      Side side;
      Price price;
      Quantity quantity;
      OrderStatus orderStatus;
      Price lastPx;
      Quantity lastQty;
      Quantity cumQty;
      uint64_t isFuture;
  };


  struct Order
  {
    Order() = default;
    Order(NanoTimestamp exchTime, OrderID orderId, Price price, Size size, SymbolVenueIndex symbolVenueIndex,
        BookSide side)
      : exchTime(exchTime), orderId(orderId), price(price), size(size), symbolVenueIndex(symbolVenueIndex), side(side)
    {}

    NanoTimestamp exchTime;
    OrderID orderId;
    Price price;
    Size size;
    SymbolVenueIndex symbolVenueIndex;
    BookSide side;
  };

  struct OrderLink : public Order, public util::IntrusiveList<OrderLink>::Hooks
  {
    OrderLink(NanoTimestamp exchTime, OrderID orderId, Price price, Size size, SymbolVenueIndex symbolVenueIndex,
        BookSide side)
      : Order(exchTime, orderId, price, size, symbolVenueIndex, side)
    {}
  };

  struct PriceLevelWithOrders : public PriceLevel
  {
    PriceLevelWithOrders() = default;
    explicit PriceLevelWithOrders(Price price) : PriceLevel(price) {}
    util::IntrusiveList<OrderLink> orders;
  };

  struct Trade
  {
    Trade() = default;

    Trade(NanoTimestamp exchTime, TradeID tradeId, Price price, Size size, BookSide side,
        TradeQual qual1 = TradeQual::REG, TradeQual qual2 = TradeQual::REG, TradeQual qual3 = TradeQual::REG,
        TradeQual qual4 = TradeQual::REG)
      : exchTime(exchTime), tradeId(tradeId), price(price), size(size), side(side)
    {
      qual[0] = qual1;
      qual[1] = qual2;
      qual[2] = qual3;
      qual[3] = qual4;
    }

    NanoTimestamp exchTime;
    TradeID tradeId;
    Price price;
    Size size;
    TradeQual qual[4];
    BookSide side;
  };

  struct AggTrade
  {
    AggTrade() = default;
    AggTrade(NanoTimestamp exchTime, TradeID tradeId, Price price, double size, uint64_t takerBuyVolume, TradeID buyerId, TradeID sellerId, uint64_t isFuture)
    : exchTime(exchTime),price(price),size(size), takerBuyVolume(takerBuyVolume), buyerId(buyerId), sellerId(sellerId), isFuture(isFuture){}
    NanoTimestamp exchTime;
    TradeID tradeId;
    Price price;
    double size;
    uint64_t takerBuyVolume;
    TradeID buyerId;
    TradeID sellerId;
    uint64_t isFuture;
  };

  struct TState
  {
    TCoarseState coarseState;
    TFineState fineState;
  };
  
  inline bool operator==(const TState& o1, const TState& o2)
  {
    return o1.coarseState == o2.coarseState && o1.fineState == o2.fineState;
  }

  inline bool operator!=(const TState& o1, const TState& o2) { return !(o1 == o2); }

  struct PriceBand
  {
    Price low;
    Price high;
  };

  struct TStatus
  {
    TStatus() = default;
    explicit TStatus(int) : instrState({TCoarseState::INVALID, TFineState::INVALID_INVALID}) {}
    TStatus(NanoTimestamp exchTime, TState instrState) : exchTime(exchTime), instrState(instrState) {}

    NanoTimestamp exchTime;
    TState instrState;
  };

  inline bool operator==(const TStatus& o1, const TStatus& o2) { return o1.instrState == o2.instrState; }
  inline bool operator!=(const TStatus& o1, const TStatus& o2) { return !(o1.instrState == o2.instrState); }

  enum class TimeInForce
  {
    DAY,
    GOOD_TILL_CANCEL,
    AT_THE_OPENING,
    IMMEDIATE_OR_CANCEL,
    FILL_OR_KILL,
    GOOD_TILL_CROSSING,
    GOOD_TILL_DATE,
    AT_THE_CLOSE,
    GOOD_FOR_SCHEDULED
  };

  enum class PegType
  {
    NONE,
    MID,
    MARKET,
    PRIMARY,
    LIMIT_PRICE
  };


  using PriceBookSeqNo = uint64_t;

  class PxComp
  {
  public:
    explicit constexpr PxComp(bool isAsk) : m_n(isAsk ? 1 : -1) {}

    bool operator()(const Price& px1, const Price& px2) const { return ((px2 - px1) * m_n) > 0; }

  private:
    int8_t m_n;
  };

  constexpr PxComp BID_PRICE_COMPARATOR(false);
  constexpr PxComp ASK_PRICE_COMPARATOR(true);

  const Price WORST_ASK_PRICE = std::nexttoward(std::numeric_limits<Price>::max(), 0.0);
  constexpr std::array<PxComp, 2> PRICE_COMPARATORS = {BID_PRICE_COMPARATOR, ASK_PRICE_COMPARATOR};
  const std::array<Price, 2> WORST_PRICES = {std::numeric_limits<Price>::min(), WORST_ASK_PRICE};

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
