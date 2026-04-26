#pragma once

#include <cstdint>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define TSTATE_XDEFS                                                                                                   \
  X(INVALID, 0, "Invalid/Unknown")                                                                                     \
  X(OPEN, 1, "Open for trading")                                                                                       \
  X(CLOSED, 2, "Closed for trading")                                                                                   \
  X(HALTED, 3, "Trading halted")                                                                                       \
  X(ACTIVE, 4, "Trading active")                                                                                       \
  X(INACTIVE, 5, "Trading inactive")                                                                                   \
  X(AUCTION, 6, "Auction market")

  enum class TCoarseState : uint8_t
  {
  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define X(name, val, cmnt) name = (val),
    TSTATE_XDEFS
#undef X
  };

  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define TSUBSTATE_INVALID_XDEFS XX(INVALID_INVALID, 0, "Invalid/Unknown")

  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define TSUBSTATE_OPEN_XDEFS                                                                                           \
  XX(OPEN_REGULAR, 0, "Regular - no special conditions")                                                               \
  XX(OPEN_AUCTION, 4, "Auction in effect")                                                                             \
  XX(OPEN_FAST, 5, "Fast market in effect")                                                                            \
  XX(OPEN_SLOW, 6, "Slow market in effect")                                                                            \
  XX(OPEN_MORNING, 7, "Morning session")                                                                               \
  XX(OPEN_AFTERNOON, 8, "Afternoon session")                                                                           \
  XX(OPEN_PRE_MARKET, 9, "Before regular market hours")                                                                \
  XX(OPEN_POST_MARKET, 10, "After regular market hours")

  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define TSUBSTATE_CLOSED_XDEFS                                                                                         \
  XX(CLOSED_REGULAR, 0, "Regular - no special conditions")                                                             \
  XX(CLOSED_PRE_MARKET, 4, "Before regular market hours")                                                              \
  XX(CLOSED_POST_MARKET, 5, "After regular market hours")                                                              \
  XX(CLOSED_AUCTION, 6, "Auction in effect")                                                                           \
  XX(CLOSED_IMBALANCE, 7, "Imbalance")                                                                                 \
  XX(CLOSED_ROTATION, 8, "Opening Rotation period")                                                                    \
  XX(CLOSED_REGULAR_CNCL, 9, "Order Cancel")                                                                           \
  XX(CLOSED_PRE_MARKET_NOCNL, 10, "No Cancel/Modification")                                                            \
  XX(CLOSED_MORNING, 11, "Morning session closed")

  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define TSUBSTATE_HALTED_XDEFS                                                                                         \
  XX(HALTED_REGULAR, 0, "Regular - no special conditions")                                                             \
  XX(HALTED_QUOTING_ALLOWED, 4, "Quoting allowed trading halted regular")                                              \
  XX(HALTED_REGULATORY, 5, "Regulatory halt in effect")                                                                \
  XX(HALTED_QUOTING_ALLOWED_REGULATORY, 6, "Quoting allowed trading halted regulatory")

  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define TSUBSTATE_AUCTION_XDEFS                                                                                        \
  XX(AUCTION_REGULAR, 0, "Regular - no special conditions")                                                            \
  XX(AUCTION_OPENING, 4, "Opening auction")                                                                            \
  XX(AUCTION_CALL_OPENING, 5, "Opening call")                                                                          \
  XX(AUCTION_CLOSING, 6, "Closing auction")                                                                            \
  XX(AUCTION_CALL_CLOSING, 7, "Closing call")                                                                          \
  XX(AUCTION_INTRADAY, 8, "Intraday/periodic auction")                                                                 \
  XX(AUCTION_VOLATILITY, 9, "Volatility auction")                                                                      \
  XX(AUCTION_CALL_INTRADAY, 10, "Intraday/periodic auction call")                                                      \
  XX(AUCTION_CALL_VOLATILITY, 11, "Volatility auction call")                                                           \
  XX(AUCTION_CALL_CLOSING_POST, 12, "Post Trading")                                                                    \
  XX(AUCTION_CALL_CLOSING_NOCNL, 13, "No Cancellation")                                                                \
  XX(AUCTION_CALL_CLOSING_RANDOM, 14, "Random Close")                                                                  \
  XX(AUCTION_CALL_OPENING_NOCNL, 15, "Opening No Cancellation")

  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define TSUBSTATE_ACTIVE_XDEFS                                                                                         \
  XX(ACTIVE_REGULAR, 0, "Regular - no special conditions")                                                             \
  XX(ACTIVE_CLOSING_ORDERS_ONLY, 4, "Closing orders only")

  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define TSUBSTATE_INACTIVE_XDEFS                                                                                       \
  XX(INACTIVE_REGULAR, 0, "Regular - no special conditions")                                                           \
  XX(INACTIVE_SUSPENDED, 4, "Suspended")                                                                               \
  XX(INACTIVE_DELISTED, 5, "Delisted")                                                                                 \
  XX(INACTIVE_EXPIRED, 6, "Expired")

  enum class TFineState : uint8_t
  {
  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define XX(name, val, cmnt) name = (val),
    TSUBSTATE_INVALID_XDEFS TSUBSTATE_OPEN_XDEFS TSUBSTATE_CLOSED_XDEFS TSUBSTATE_HALTED_XDEFS TSUBSTATE_AUCTION_XDEFS
        TSUBSTATE_ACTIVE_XDEFS TSUBSTATE_INACTIVE_XDEFS
#undef XX
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
