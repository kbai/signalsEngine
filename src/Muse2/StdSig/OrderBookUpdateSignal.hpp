#pragma once

#include <Muse2/Common/MarketData.hpp>
#include <Muse2/Common/Registry.hpp>
#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  struct OrderBookUpdateSignal
  {
    static constexpr SigType TYPE = "OBUpdate";
    static constexpr SigVersion VERSION = 0;
    static const SigTypeID TYPE_ID;
    static constexpr SigDimCount DIMS = 1;
    inline static const SigCSVHeadersList CSV_HEADERS = {};

    static constexpr SigSize getSigSize(SigDim updateCount)
    {
      return sizeof(OrderBookUpdateSignal) + updateCount * sizeof(OrderUpdate);
    }
    static SigSize getSigSize(const SigDims& dims) { return getSigSize(dims[0]); }
    static SigSize getSigSize(const SigHeader& sig)
    {
      return getSigSize(reinterpret_cast<const OrderBookUpdateSignal&>(sig).updateCount); // NOLINT
    }
    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    enum class Action : uint8_t
    {
      ADD,
      UPDATE,
      DELETE
    };

    struct OrderUpdate
    {
      int64_t exchTime;
      OrderID orderId;
      double price;
      Size size;
      BookSide bookSide;
      Action action;
#if defined(__clang__) // Do not pack when using clang to avoid ASAN alignment errors.
    };
#else
    } __attribute__((packed));
#endif

    OrderBookUpdateSignal(SigDim updateCount, NanoTimestamp time, PriceBookSeqNo seqNo, bool isSnapshot)
      : h(TYPE_ID, time, getSigSize(updateCount)), seqNo(seqNo), updateCount(updateCount), isSnapshot(isSnapshot)
    {}

    void setUpdateCount(SigDim newUpdateCount);

    SigHeader h;
    PriceBookSeqNo seqNo;
    SigDim updateCount;
    uint8_t isSnapshot;
    OrderUpdate updates[];
  };

  static_assert(IsSignal_v<OrderBookUpdateSignal>);
  static_assert(
      std::is_standard_layout_v<OrderBookUpdateSignal> && std::is_trivially_copyable_v<OrderBookUpdateSignal>);

  //------------------------------------------------------------------------------------------------------------------//
