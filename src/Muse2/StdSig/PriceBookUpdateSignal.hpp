#pragma once

#include <Muse2/Common/MarketData.hpp>
#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  struct PriceBookUpdateSignal :ScalarSignal<PriceBookUpdateSignal>
  {
    static constexpr SigType TYPE = "PBUpdate";
    static const SigTypeID TYPE_ID;
    static constexpr SigDimCount DIMS = 0;

    static std::vector<std::string> getCsvHeaders(const SigDims& sigDims){return {"Incremental/Snapshot", "Exch Time", "Book Side", "Price", "Size", "Order Count"};};

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    struct PriceLevelUpdate
    {
      PriceLevelUpdate(NanoTimestamp exchTime, Price price, Size size, OrderCount orderCount, BookSide bookSide)
        : exchTime(exchTime.time_since_epoch().count()),
          price(price),
          size(size),
          orderCount(orderCount),
          bookSide(bookSide)
      {}

      int64_t exchTime;
      double price;
      uint32_t size;
      uint32_t orderCount;
      BookSide bookSide;
    } __attribute__((packed));

    PriceBookUpdateSignal(
        NanoTimestamp engineTime,
        NanoTimestamp exchTime,
        Price price,
        Size size,
        OrderCount orderCount,
        BookSide bookSide)
      : h(TYPE_ID, engineTime, sizeof(PriceBookUpdateSignal))
      , updateCount(1)
      , update(exchTime, price, size, orderCount, bookSide)
    {}

    // Backwards-compatible ctor: uses engine time "now" for the header.
    PriceBookUpdateSignal(NanoTimestamp exchTime, Price price, Size size, OrderCount orderCount, BookSide bookSide)
      : PriceBookUpdateSignal(Clock::nonBulletNow(), exchTime, price, size, orderCount, bookSide)
    {}

    SigHeader h;
    SigDim updateCount;
    PriceLevelUpdate update;
  };

  static_assert(IsSignal_v<PriceBookUpdateSignal>);
  static_assert(
      std::is_standard_layout_v<PriceBookUpdateSignal> && std::is_trivially_copyable_v<PriceBookUpdateSignal>);
}

  //------------------------------------------------------------------------------------------------------------------//
