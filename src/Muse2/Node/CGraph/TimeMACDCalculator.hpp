#pragma once

#include <Muse2/Common/CGraph/CGPublishingNode.hpp>
#include <Muse2/StdSig/FloatSignal.hpp>

namespace muse2::cg
{
  // TimeMACDCalculator
  // Reuses existing EMA calculators by consuming two FloatSignal inputs:
  //  - short EMA signal
  //  - long  EMA signal
  //
  // On each update where both inputs are updated, publishes a return-style MACD in basis points (bps):
  //   MACD_bps = 10000 * log(EMA_short / EMA_long)
  class TimeMACDCalculator final : public muse2::cg::CGPublishingNode<muse2::comp::FloatSignal>
  {
  public:
    TimeMACDCalculator(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex,
        SigName inputShortSig, SigName inputLongSig);
    ~TimeMACDCalculator() final = default;

    TimeMACDCalculator(const TimeMACDCalculator&) = delete;
    TimeMACDCalculator(TimeMACDCalculator&&) noexcept = delete;
    TimeMACDCalculator& operator=(const TimeMACDCalculator&) = delete;
    TimeMACDCalculator& operator=(TimeMACDCalculator&&) noexcept = delete;

    void onInputsSetup() final;
    void onUpdate() final;

  private:
    SigName m_inputShortSig;
    SigName m_inputLongSig;

    muse2::cg::Input<muse2::comp::FloatSignal> m_shortInput;
    muse2::cg::Input<muse2::comp::FloatSignal> m_longInput;
  };
}
