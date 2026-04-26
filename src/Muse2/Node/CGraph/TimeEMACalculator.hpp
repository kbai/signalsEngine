#pragma once

#include <Muse2/Common/CGraph/CGPublishingNode.hpp>
#include <Muse2/StdSig/AggTradeSignal.hpp>
#include <Muse2/StdSig/FloatSignal.hpp>

namespace muse2::cg
{
  // TimeEMACalculator
  // Computes an exponential moving average of trade price with time-based decay.
  // For each incoming trade at time t:
  //   decayFactor = exp(-dt / tau)
  //   ema := decayFactor * ema + (1 - decayFactor) * price
  // Publishes the EMA as a FloatSignal.
  class TimeEMACalculator final : public muse2::cg::CGPublishingNode<muse2::comp::FloatSignal>
  {
  public:
    TimeEMACalculator(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex,
        double tauSeconds = 60.0);
    ~TimeEMACalculator() final = default;

    TimeEMACalculator(const TimeEMACalculator&) = delete;
    TimeEMACalculator(TimeEMACalculator&&) noexcept = delete;
    TimeEMACalculator& operator=(const TimeEMACalculator&) = delete;
    TimeEMACalculator& operator=(TimeEMACalculator&&) noexcept = delete;

    void onInputsSetup() final;
    void onUpdate() final;

  private:
    bool m_initialized = false;
    double m_tauSeconds;
    double m_emaPrice = 0.0;
    NanoTimestamp m_lastTime{};

    muse2::cg::Input<muse2::comp::AggTradeSignal> m_tradeInput;
  };
}
