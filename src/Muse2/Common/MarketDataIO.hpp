#pragma once

#include "DateTime.hpp"
#include "MarketData.hpp"

#include <iomanip>
#include <iostream>
#include <string_view>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//
  // Manipulators
  //------------------------------------------------------------------------------------------------------------------//

  class PennyDigits
  {
  public:
    static constexpr uint32_t DEFAULT = 4;

    static uint32_t getPennyDigits(std::ostream& os) { return os.iword(X_INDEX) + DEFAULT; }

    static void setPennyDigits(std::ostream& os, uint32_t digits) { os.iword(X_INDEX) = int(digits) - DEFAULT; }

    explicit PennyDigits(uint32_t digits) { m_digits = digits; }

  private:
    static const int X_INDEX;

    uint32_t m_digits;

    friend std::ostream& operator<<(std::ostream& os, const PennyDigits& o)
    {
      setPennyDigits(os, o.m_digits);
      return os;
    }
  };

  //------------------------------------------------------------------------------------------------------------------//
  // To/from stream
  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, Price price);
  std::ostream& operator<<(std::ostream& os, BookSide s);
  std::ostream& operator<<(std::ostream& os, const PriceSize& ps);
  std::ostream& operator<<(std::ostream& os, const Trade& trade);
  std::ostream& operator<<(std::ostream& os, const AggTrade& aggTrade);
  std::ostream& operator<<(std::ostream& os, TCoarseState tstate);
  std::ostream& operator<<(std::ostream& os, const TState& tradingState);
  std::ostream& operator<<(std::ostream& os, const TStatus& tstatus);
  std::ostream& operator<<(std::ostream& os, const PriceLevel& priceLevel);
  std::ostream& operator<<(std::ostream& os, const Order& order);
  std::ostream& operator<<(std::ostream& os, const TimeInForce& tif);
  std::ostream& operator<<(std::ostream& os, const PegType& pegType);
  std::ostream& operator<<(std::ostream& os, const Side& side);
  std::ostream& operator<<(std::ostream& os, const OrderStatus& orderStatus);

  std::ostream& operator<<(std::ostream& os, TradeQual tradeQual);
  TradeQual parseTradeQual(const std::string_view& literal);
  OrderStatus parseOrderStatus(const std::string_view& literal);
  Side parseOrderSide(const std::string_view& literal);
  std::istream& operator>>(std::istream& is, TradeQual& s);

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TItr>
  std::ostream& printPriceBook(
      std::ostream& os, TItr bidBegin, TItr bidEnd, TItr askBegin, TItr askEnd, BookSize maxLevels = 5)
  {
    auto bidItr = bidBegin;
    auto askItr = askBegin;

    constexpr uint32_t MAX_ORD_LEN = 4;
    constexpr uint32_t MAX_SIZE_LEN = 7;
    constexpr uint32_t MAX_DOLLAR_PRICE_LEN = 4;

    auto subSecondDigits = SubSecondDigits::getSubSecondDigits(os);
    auto subPennyDigits = PennyDigits::getPennyDigits(os);

    const uint32_t lineLen = 13 + subSecondDigits + MAX_ORD_LEN + MAX_SIZE_LEN + MAX_DOLLAR_PRICE_LEN + subPennyDigits;

    os << std::right << std::setw(static_cast<int>(9 + subSecondDigits)) << "TIME" << ' '
       << std::setw(static_cast<int>(MAX_ORD_LEN)) << "ORD" << ' ' << std::setw(static_cast<int>(MAX_SIZE_LEN))
       << "SIZE" << ' ' << std::setw(static_cast<int>(MAX_DOLLAR_PRICE_LEN + 1 + subPennyDigits)) << "PRICE"
       << " | " << std::left << std::setw(static_cast<int>(MAX_DOLLAR_PRICE_LEN + 1 + subPennyDigits)) << "PRICE" << ' '
       << std::setw(static_cast<int>(MAX_SIZE_LEN)) << "SIZE" << ' ' << std::setw(static_cast<int>(MAX_ORD_LEN))
       << "ORD" << ' ' << std::setw(static_cast<int>(9 + subSecondDigits)) << "TIME" << std::endl;

    for (uint32_t i = 0; i < lineLen; i++)
      os << '-';
    os << " | ";
    for (uint32_t i = 0; i < lineLen; i++)
      os << '-';
    os << std::endl;

    os << SubSecondDigits(subSecondDigits);

    while ((bidItr != bidEnd || askItr != askEnd) && maxLevels)
    {
      if (bidItr != bidEnd)
      {
        os << std::right << bidItr->exchTime << ' ' << std::setw(static_cast<int>(MAX_ORD_LEN)) << bidItr->orderCount
           << ' ' << std::setw(static_cast<int>(MAX_SIZE_LEN)) << bidItr->size << ' '
           << std::setw(static_cast<int>(MAX_DOLLAR_PRICE_LEN + 1 + subPennyDigits)) << bidItr->price;

        ++bidItr;
      }
      else
      {
        os << std::setw(lineLen) << ' ';
      }
      os << " | ";

      if (askItr != askEnd)
      {
        os << std::left << std::setw(static_cast<int>(MAX_DOLLAR_PRICE_LEN + 1 + subPennyDigits)) << askItr->price
           << ' ' << std::setw(static_cast<int>(MAX_SIZE_LEN)) << askItr->size << ' '
           << std::setw(static_cast<int>(MAX_ORD_LEN)) << askItr->orderCount << ' ' << askItr->exchTime;

        ++askItr;
      }
      os << std::endl;

      --maxLevels;
    }

    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TPriceBook>
  std::ostream& printPriceBook(std::ostream& os, const TPriceBook& priceBook, BookSize maxLevels)
  {
    auto& bids = priceBook.template get<BookSide::BID>();
    auto& asks = priceBook.template get<BookSide::ASK>();

    return printPriceBook(os, bids.cbegin(), bids.cend(), asks.cbegin(), asks.cend(), maxLevels);
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
