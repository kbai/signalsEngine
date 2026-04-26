#pragma once

#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  // Exponentially-weighted book size imbalance.
  // bidWeightedSize / askWeightedSize are computed with an exponential decay from top-of-book.
  // imbalance is normalized to [-1, 1] as (bid - ask) / (bid + ask).
  // bestBidPx / bestAskPx are top-of-book prices at the time the signal was produced.
  struct BookImbalanceSignal : public ScalarSignal<BookImbalanceSignal>
  {
    using ValueType = double;

    static constexpr SigType TYPE = "BookImb";
    static const SigTypeID TYPE_ID;

    static std::vector<std::string> getCsvHeaders(const SigDims&)
    {
      return {"BidWeighted", "AskWeighted", "Imbalance", "BestBidPx", "BestAskPx"};
    }

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    SigHeader h;
    ValueType bidWeightedSize{};
    ValueType askWeightedSize{};
    ValueType imbalance{};
    ValueType bestBidPx{};
    ValueType bestAskPx{};

    explicit BookImbalanceSignal(NanoTimestamp time = {}) : h(TYPE_ID, time, sizeof(BookImbalanceSignal)) {}

    BookImbalanceSignal(NanoTimestamp time, ValueType bidWeightedSize, ValueType askWeightedSize, ValueType imbalance,
        ValueType bestBidPx, ValueType bestAskPx)
      : h(TYPE_ID, time, sizeof(BookImbalanceSignal)),
        bidWeightedSize(bidWeightedSize),
        askWeightedSize(askWeightedSize),
        imbalance(imbalance),
        bestBidPx(bestBidPx),
        bestAskPx(bestAskPx)
    {}
  };

  static_assert(IsSignal_v<BookImbalanceSignal>);
  static_assert(std::is_standard_layout_v<BookImbalanceSignal> && std::is_trivially_copyable_v<BookImbalanceSignal>);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
