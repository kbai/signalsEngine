#pragma once

#include <Muse2/Common/MarketData.hpp>
#include <Muse2/Common/PriceBook.hpp>
#include <Muse2/Common/Registry.hpp>
#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  struct BookChangeSignal : public ScalarSignal<BookChangeSignal> // NOLINT(cppcoreguidelines-pro-type-member-init)
  {
    enum class Action : uint8_t
    {
      NOOP,
      ADD,
      UPDATE,
      DELETE
    };

    static constexpr SigType TYPE = "BookChange";
    static constexpr SigVersion VERSION = 0;
    static const SigTypeID TYPE_ID;
    inline static const SigCSVHeadersList CSV_HEADERS = {};

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    // With order
    BookChangeSignal(NanoTimestamp time, NanoTimestamp applRxTime, NanoTimestamp applTxTime, bool clear, bool commit,
        PriceBookSeqNo seqNo, Action priceLevelAction, const PriceLevel& priceLevel, Action orderAction,
        const Order& order)
     : h(TYPE_ID, time, sizeof(BookChangeSignal)),
        applRxTime(applRxTime),
        applTxTime(applTxTime),
        clear(clear ? 1 : 0),
        commit(commit ? 1 : 0),
        priceLevelAction(priceLevelAction),
        orderAction(orderAction),
        updateCount(0),
        seqNo(seqNo),
        priceLevel(priceLevel),
        order(order)
    {}

    // Without order
    BookChangeSignal(NanoTimestamp time, NanoTimestamp applRxTime, NanoTimestamp applTxTime, bool clear, bool commit,
        BookSide side, PriceBookSeqNo seqNo, Action priceLevelAction, const PriceLevel& priceLevel)
      : h(TYPE_ID, time, sizeof(BookChangeSignal)),
        applRxTime(applRxTime),
        applTxTime(applTxTime),
        clear(clear ? 1 : 0),
        commit(commit ? 1 : 0),
        priceLevelAction(priceLevelAction),
        orderAction(Action::NOOP),
        updateCount(0),
        seqNo(seqNo),
        priceLevel(priceLevel)
    {
      order.side = side;
    }

    // Clear side
    BookChangeSignal(
        NanoTimestamp time, NanoTimestamp applRxTime, NanoTimestamp applTxTime, BookSide side, PriceBookSeqNo seqNo)
      : h(TYPE_ID, time, sizeof(BookChangeSignal)),
        applRxTime(applRxTime),
        applTxTime(applTxTime),
        clear(1),
        commit(0),
        priceLevelAction(Action::NOOP),
        orderAction(Action::NOOP),
        updateCount(0),
        seqNo(seqNo)
    {
      priceLevel.size = 0;
      order.side = side;
    }

    SigHeader h;
    NanoTimestamp applRxTime;
    NanoTimestamp applTxTime;
    uint8_t clear;
    uint8_t commit;
    Action priceLevelAction;
    Action orderAction;
    uint32_t updateCount;
    PriceBookSeqNo seqNo;
    PriceLevel priceLevel;
    Order order;
  };

  static_assert(IsSignal_v<BookChangeSignal>);
  static_assert(std::is_standard_layout_v<BookChangeSignal> && std::is_trivially_copyable_v<BookChangeSignal>);

  //------------------------------------------------------------------------------------------------------------------//
