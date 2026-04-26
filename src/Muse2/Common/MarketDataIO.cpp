#include "DateTime.hpp"
#include "Exception.hpp"
#include "MarketDataIO.hpp"

#include <Muse2/Util/Opt.hpp>

#include <iomanip>
#include <strings.h>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//
  // Manipulators
  //-----------------------------------------------------------------------------//
  // Manipulators
  //------------------------------------------------------------------------------------------------------------------//

  const int PennyDigits::X_INDEX = std::ios_base::xalloc();

  //------------------------------------------------------------------------------------------------------------------//
  // To/from stream
  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, Price price)
  {
    auto pennyDigits = PennyDigits::getPennyDigits(os);

    if (_likely(price.ok()))
      os << std::fixed << std::setprecision(pennyDigits) << double(price);
    else
      os << "INV";

    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, BookSide s)
  {
    switch (s)
    {
      case BookSide::BID: os << "Bid"; break;
      case BookSide::ASK: os << "Ask"; break;
      default: os << "Unknown"; break;
    }

    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const PriceSize& ps)
  {
    os << ps.price << '/' << ps.size;
    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const Trade& trade)
  {
    //util::time::printTime(os, trade.exchTime)
    os << trade.exchTime << ' ' << trade.price << '/' << trade.size << ' ';
    for (uint32_t i = 0; i < 4; i++)
    {
      if (i)
        os << '/';
      os << trade.qual[i];
    }
    os << ' ' << trade.tradeId << ' ' << "side: " << trade.side;
    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//
    std::ostream& operator<<(std::ostream& os, const AggTrade& aggTrade)
  {
    //util::time::printTime(os, trade.exchTime)
    os << aggTrade.exchTime << ' ' << aggTrade.price << '/' << aggTrade.size << ' ';
    os << ' ' << aggTrade.tradeId << ' ' << "side: " << aggTrade.takerBuyVolume << " tradeId:" << aggTrade.tradeId << " buyerId:"<<aggTrade.buyerId
    <<" sellerId:" << aggTrade.sellerId;
    return os;
  }


  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, TCoarseState tstate)
  {
    switch (tstate)
    {
      // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define X(name, val, cmnt)                                                                                             \
  case TCoarseState::name: os << #name; break;
      TSTATE_XDEFS
#undef X
      default: os << "<unknown>"; break;
    }

    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define XX(name, val, cmnt)                                                                                            \
  case TFineState::name: os << #name; break;
  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define X(name, val, cmnt)                                                                                             \
  std::ostream& printSubstate_##name(std::ostream& os, TFineState tsubstate) /* NOLINT */                              \
  {                                                                                                                    \
    switch (tsubstate)                                                                                                 \
    {                                                                                                                  \
      TSUBSTATE_##name##_XDEFS default : os << "<unknown>";                                                            \
      break;                                                                                                           \
    }                                                                                                                  \
    return os;                                                                                                         \
  }

  // NOLINTNEXTLINE
  TSTATE_XDEFS

#undef X
#undef XX

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const TState& tradingState)
  {
    switch (tradingState.coarseState)
    {
      // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define X(name, val, cmnt)                                                                                             \
  case TCoarseState::name:                                                                                             \
    os << #name << '/';                                                                                                \
    printSubstate_##name(os, tradingState.fineState);                                                                  \
    break;
      TSTATE_XDEFS
#undef X
      default: os << "<unknown>"; break;
    }

    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const TStatus& tstatus)
  {
    os << tstatus.exchTime << ' ' << tstatus.instrState;
    /*if (tstatus.priceBand.low != INVALID_PRICE || tstatus.priceBand.high != INVALID_PRICE)
    {
      os << ", priceBand [";
      printPrice(os, tstatus.priceBand.low) << " - ";
      printPrice(os, tstatus.priceBand.high) << "]";
    }
    os << ", ssRestr=" << (tstatus.shortSaleRestricted ? "YES" : "NO");*/
    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const PriceLevel& priceLevel)
  {
    os << '[' << priceLevel.exchTime << "] ";
    os << priceLevel.price << '/' << priceLevel.size << '/' << priceLevel.orderCount;
    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const Order& order)
  {
    os << '[' << order.exchTime << "] " << order.side << ' ' << order.price << '/' << order.size
       << " id=" << order.orderId;
    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const TimeInForce& tif)
  {
    switch (tif)
    {
      case TimeInForce::DAY: os << "Day"; break;
      case TimeInForce::GOOD_TILL_CANCEL: os << "GoodTillCancel"; break;
      case TimeInForce::AT_THE_OPENING: os << "AtTheOpening"; break;
      case TimeInForce::IMMEDIATE_OR_CANCEL: os << "ImmediateOrCancel"; break;
      case TimeInForce::FILL_OR_KILL: os << "FillOrKill"; break;
      case TimeInForce::GOOD_TILL_CROSSING: os << "GoodTillCrossing"; break;
      case TimeInForce::GOOD_TILL_DATE: os << "GoodTillDate"; break;
      case TimeInForce::AT_THE_CLOSE: os << "AtTheClose"; break;
      case TimeInForce::GOOD_FOR_SCHEDULED: os << "GoodForScheduled"; break;
    }
    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const PegType& pegType)
  {
    switch (pegType)
    {
      case PegType::NONE: os << "None"; break;
      case PegType::MID: os << "Mid"; break;
      case PegType::MARKET: os << "Market"; break;
      case PegType::PRIMARY: os << "Primary"; break;
      case PegType::LIMIT_PRICE: os << "LimitPrice"; break;
    }
    return os;
  }

  std::ostream& operator<<(std::ostream& os, const Side& side)
  {
    switch (side)
    {
      case Side::BUY: os << "BUY"; break;
      case Side::SELL: os << "SELL"; break;
      case Side::SHORT_SELL: os << "SHORT_SELL"; break;
      default: os << "UNKNOWN"; break;
    }
    return os;
  }

  std::ostream& operator<<(std::ostream& os, const OrderStatus& orderStatus)
  {
    switch (orderStatus)
    {
      case OrderStatus::New: os << "NEW"; break;
      case OrderStatus::PendingNew: os << "PENDING_NEW"; break;
      case OrderStatus::PartialFilled: os << "PARTIALLY_FILLED"; break;
      case OrderStatus::PendingCancel: os << "PENDING_CANCEL"; break;
      case OrderStatus::Canceled: os << "CANCELED"; break;
      case OrderStatus::Filled: os << "FILLED"; break;
      case OrderStatus::Expired: os << "EXPIRED"; break;
      case OrderStatus::Rejected: os << "REJECTED"; break;
      default: os << "UNKNOWN"; break;
    }
    return os;
  }
  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, TradeQual tradeQual)
  {
    switch (tradeQual)
    {
//#undef OVERFLOW
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define X(name, val, cmnt)                                                                                             \
  case TradeQual::name: os << #name; break;
      TRADE_QUAL_XDEFS
#undef X
      default: os << "<unknown>"; break;
    }
    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  TradeQual parseTradeQual(const std::string_view& literal)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define X(name, val, cmnt)                                                                                             \
  if (!strcasecmp(&literal.front(), #name))                                                                            \
    return TradeQual::name;
    TRADE_QUAL_XDEFS
#undef X

    std::stringstream ss;
    ss << "Unknown trade qualifier '" << literal << "'";
    throw RuntimeException(ss.str());
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::istream& operator>>(std::istream& is, TradeQual& s)
  {
    constexpr std::size_t N = 32;
    char buf[N];

    is.getline(static_cast<char*>(buf), N);

    if (is)
      s = parseTradeQual(static_cast<char*>(buf));

    return is;
  }

  OrderStatus parseOrderStatus(const std::string_view& literal)
  {
    if (literal == "PENDING_NEW") {
      return OrderStatus::PendingNew;
    } else if (literal == "NEW") {
      return OrderStatus::New;
    } else if (literal == "PARTIALLY_FILLED") {
      return OrderStatus::PartialFilled;
    } else if (literal == "FILLED") {
      return OrderStatus::Filled;
    } else if (literal == "PENDING_CANCEL") {
      return OrderStatus::PendingCancel;
    } else if (literal == "REJECTED") {
      return OrderStatus::Rejected;
    } else if (literal == "EXPIRED") {
      return OrderStatus::Expired;
    } else if (literal == "CANCELED") {
      return OrderStatus::Canceled;
    } else {
        std::cout << "Unknown input " << literal << std::endl;
      return OrderStatus::Unknown;
    }
  }

  Side parseOrderSide(const std::string_view& literal)
  {
    if (literal == "BUY") {
      return Side::BUY;
    } else if (literal == "SELL") {
      return Side::SELL;
    } else if (literal == "SHORT_SELL") {
      return Side::SHORT_SELL;
    } else {
      return Side::UNKNOWN;
    }

  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
