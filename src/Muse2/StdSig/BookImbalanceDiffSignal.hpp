#pragma once

#include <Muse2/Common/Signal.hpp>

namespace muse2::comp
{
  // Difference between two BookImbalanceSignal streams (A - B).
  struct BookImbalanceDiffSignal : public ScalarSignal<BookImbalanceDiffSignal>
  {
    using ValueType = double;

    static constexpr SigType TYPE = "BookImbDiff";
    static const SigTypeID TYPE_ID;

    static std::vector<std::string> getCsvHeaders(const SigDims&)
    {
      return {"BidWeightedDiff", "AskWeightedDiff", "ImbalanceDiff"};
    }

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    SigHeader h;
    ValueType bidWeightedSizeDiff{};
    ValueType askWeightedSizeDiff{};
    ValueType imbalanceDiff{};

    explicit BookImbalanceDiffSignal(NanoTimestamp time = {}) : h(TYPE_ID, time, sizeof(BookImbalanceDiffSignal)) {}

    BookImbalanceDiffSignal(NanoTimestamp time, ValueType bidDiff, ValueType askDiff, ValueType imbDiff)
      : h(TYPE_ID, time, sizeof(BookImbalanceDiffSignal)),
        bidWeightedSizeDiff(bidDiff),
        askWeightedSizeDiff(askDiff),
        imbalanceDiff(imbDiff)
    {}
  };

  static_assert(IsSignal_v<BookImbalanceDiffSignal>);
  static_assert(std::is_standard_layout_v<BookImbalanceDiffSignal> &&
                std::is_trivially_copyable_v<BookImbalanceDiffSignal>);

} // namespace muse2::comp
