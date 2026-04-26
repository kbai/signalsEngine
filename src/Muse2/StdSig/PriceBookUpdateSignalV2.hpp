#pragma once

#include <Muse2/Common/MarketData.hpp>
#include <Muse2/Common/Registry.hpp>
#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  struct PriceBookUpdateSignalV2
  {
    static constexpr SigType TYPE = "PBUpdateV2";
    static constexpr SigVersion VERSION = 0;
    static const SigTypeID TYPE_ID;
    static constexpr SigDimCount DIMS = 1;
    inline static const SigCSVHeadersList CSV_HEADERS = {"Incremental/Snapshot", "Update Count", "Seq", "Action",
        "Exch Time", "Book Side", "Price", "Size", "Order Count"};

    static constexpr SigSize getSigSize(SigDim updateCount)
    {
      return sizeof(PriceBookUpdateSignalV2) + updateCount * sizeof(PriceLevelUpdate);
    }
    static SigSize getSigSize(const SigDims& dims) { return getSigSize(dims[0]); }
    static SigSize getSigSize(const SigHeader& sig)
    {
      return getSigSize(reinterpret_cast<const PriceBookUpdateSignalV2&>(sig).updateCount); // NOLINT
    }

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    enum class Action : uint8_t
    {
      ADD,
      UPDATE,
      DELETE
    };

    struct PriceLevelUpdate
    {
      int64_t exchTime;
      double price;
      uint32_t size;
      uint32_t orderCount;
      BookSide bookSide;
      Action action;
#if defined(__clang__) // Do not pack when using clang to avoid ASAN alignment errors.
    };
#else
    } __attribute__((packed));
#endif

    PriceBookUpdateSignalV2(SigDim updateCount, NanoTimestamp time, PriceBookSeqNo seqNo, bool isSnapshot)
      : h(TYPE_ID, time, getSigSize(updateCount)), seqNo(seqNo), updateCount(updateCount), isSnapshot(isSnapshot)
    {}

    void setUpdateCount(SigDim newUpdateCount);

    SigHeader h;
    PriceBookSeqNo seqNo;
    SigDim updateCount;
    uint8_t isSnapshot;
    PriceLevelUpdate updates[];
  };

  static_assert(IsSignal_v<PriceBookUpdateSignalV2>);
  static_assert(
      std::is_standard_layout_v<PriceBookUpdateSignalV2> && std::is_trivially_copyable_v<PriceBookUpdateSignalV2>);

  //------------------------------------------------------------------------------------------------------------------//
