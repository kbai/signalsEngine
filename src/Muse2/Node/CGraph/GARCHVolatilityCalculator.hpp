#pragma once
#include <Muse2/StdSig/AggTradeSignal.hpp>
#include <Muse2/Common/CGraph/CGPublishingNode.hpp>
#include <Muse2/StdSig/FloatSignal.hpp>

namespace muse2::cg
{
  // GARCH(1,1) Volatility Calculator
  // Computes volatility from trade prices using Generalized Autoregressive Conditional Heteroskedasticity model
  // σ²_t = ω + α * ε²_{t-1} + β * σ²_{t-1}
  class GARCHVolatilityCalculator final : public muse2::cg::CGPublishingNode<muse2::comp::FloatSignal>
  {
  public:
    GARCHVolatilityCalculator(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex,
                              double omega = 0.0001, double alpha = 0.1, double beta = 0.8);
    ~GARCHVolatilityCalculator() final = default;
    GARCHVolatilityCalculator(const GARCHVolatilityCalculator& /*o*/) = delete;
    GARCHVolatilityCalculator(GARCHVolatilityCalculator&& /*o*/) noexcept = delete;
    GARCHVolatilityCalculator& operator=(const GARCHVolatilityCalculator& /*o*/) = delete;
    GARCHVolatilityCalculator& operator=(GARCHVolatilityCalculator&& /*o*/) noexcept = delete;

    void onInputsSetup() final;

    void onUpdate() final;

  private:
    double m_previousPrice = 0.0;       // Previous trade price for return calculation
    double m_variance = 0.0;             // Current conditional variance (σ²)
    bool m_initialized = false;
    
    // GARCH parameters
    double m_omega;                      // Long-run variance component
    double m_alpha;                      // ARCH effect (reaction to shocks)
    double m_beta;                       // GARCH effect (persistence)
    
    muse2::cg::Input<muse2::comp::AggTradeSignal> m_tradeInput;
  };
}
