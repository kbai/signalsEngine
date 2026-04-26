#pragma once

#include <Muse2/Common/CGraph/CGPublishingNode.hpp>
#include <Muse2/StdSig/AggTradeSignal.hpp>
#include <Muse2/StdSig/FloatSignal.hpp>

namespace muse2::cg
{
  // TimeVolatilityCalculator
  // Calculates a running EWMA-based standard deviation of trade log-returns,
  // with the EWMA decay weight determined by elapsed time between trades.
  //
  // For each incoming trade at time t:
  //   decayFactor = exp(-dt / tau)
  //   r = log(price / ewmaPrice)
  //   var := decayFactor * var + (1 - decayFactor) * r^2
  //   ewmaPrice := decayFactor * ewmaPrice + (1 - decayFactor) * price
  // Publishes volatility sigma = sqrt(var).
  class TimeVolatilityCalculator final : public muse2::cg::CGPublishingNode<muse2::comp::FloatSignal>
  {
  public:
    TimeVolatilityCalculator(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex,
        double tauSeconds = 60.0);
    ~TimeVolatilityCalculator() final = default;

    TimeVolatilityCalculator(const TimeVolatilityCalculator&) = delete;
    TimeVolatilityCalculator(TimeVolatilityCalculator&&) noexcept = delete;
    TimeVolatilityCalculator& operator=(const TimeVolatilityCalculator&) = delete;
    TimeVolatilityCalculator& operator=(TimeVolatilityCalculator&&) noexcept = delete;

    void onInputsSetup() final;
    void onUpdate() final;

  private:
    bool m_initialized = false;
    double m_tauSeconds;
    double m_ewmaPrice = 0.0;
    double m_volatilitySquared = 0.0;
    NanoTimestamp m_lastTime{};

    muse2::cg::Input<muse2::comp::AggTradeSignal> m_tradeInput;
  };
}
