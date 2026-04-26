#pragma once

#include <Muse2/Common/CGraph/CGPublishingNode.hpp>
#include <Muse2/StdSig/BookImbalanceSignal.hpp>
#include <Muse2/StdSig/PriceBookCommitSignal.hpp>

namespace muse2::cg
{
  class BookImbalanceCalculator final : public muse2::cg::CGPublishingNode<muse2::comp::BookImbalanceSignal>
  {
  public:
    BookImbalanceCalculator(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex,
        const SigName& inputCommitSigName, double bookDecay, std::size_t maxLevels);
    ~BookImbalanceCalculator() final = default;

    BookImbalanceCalculator(const BookImbalanceCalculator&) = delete;
    BookImbalanceCalculator(BookImbalanceCalculator&&) noexcept = delete;
    BookImbalanceCalculator& operator=(const BookImbalanceCalculator&) = delete;
    BookImbalanceCalculator& operator=(BookImbalanceCalculator&&) noexcept = delete;

    void onInputsSetup() final;
    void onUpdate() final;

  private:
    SigName m_inputCommitSigName;
    double m_bookDecay;
    std::size_t m_maxLevels;

    muse2::cg::Input<muse2::comp::PriceBookCommitSignal> m_commitInput;
  };
} // namespace muse2::cg
