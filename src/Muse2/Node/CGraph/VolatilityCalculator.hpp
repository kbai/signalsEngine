#pragma once
#include <Muse2/StdSig/AggTradeSignal.hpp>
#include <Muse2/Common/CGraph/CGPublishingNode.hpp>
#include <Muse2/StdSig/FloatSignal.hpp>

namespace muse2::cg
{
  // VolatilityCalculator
  // Calculates a running EWMA-based standard deviation of trade log-returns.
  // - r_t = log(price_t / price_{t-1})
  // - variance EWMA uses a volume-based decayFactor = exp(-size / alpha)
  // Emits a `FloatSignal` containing the current volatility in *return* units
  // (dimensionless), i.e. σ = sqrt(EWMA(r^2)).
  class VolatilityCalculator final : public muse2::cg::CGPublishingNode<muse2::comp::FloatSignal>
  {
  public:
    VolatilityCalculator(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex, double alpha = 1000);
    ~VolatilityCalculator() final = default;
    VolatilityCalculator(const VolatilityCalculator& /*o*/) = delete;
    VolatilityCalculator(VolatilityCalculator&& /*o*/) noexcept = delete;
    VolatilityCalculator& operator=(const VolatilityCalculator& /*o*/) = delete;
    VolatilityCalculator& operator=(VolatilityCalculator&& /*o*/) noexcept = delete;

    void onInputsSetup() final;

    void onUpdate() final;

  private:
    bool m_initialized = false;
    double m_alpha;                               // Smoothing factor
    double m_ewmaPrice = 0.0;                     // EWMA of price
    double m_volatilitySquared = 0.0;             // EWMA of squared returns
    
    muse2::cg::Input<muse2::comp::AggTradeSignal> m_tradeInput;
  };
}
