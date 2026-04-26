#pragma once
#include <Muse2/StdSig/AggTradeSignal.hpp>
#include <Muse2/Common/CGraph/CGPublishingNode.hpp>
#include <Muse2/StdSig/FloatSignal.hpp>

namespace muse2::cg
{
  class EMACalculation final : public muse2::cg::CGPublishingNode<muse2::comp::FloatSignal>
  {
  public:
    EMACalculation(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex, double alpha = 0.3);
    ~EMACalculation() final = default;
    EMACalculation(const EMACalculation& /*o*/) = delete;
    EMACalculation(EMACalculation&& /*o*/) noexcept = delete;
    EMACalculation& operator=(const EMACalculation& /*o*/) = delete;
    EMACalculation& operator=(EMACalculation&& /*o*/) noexcept = delete;

    void onInputsSetup() final;

    void onUpdate() final;

  private:
    double m_ewmaPrice = 0.0;  // Exponentially weighted sum of (price * volume)
    bool m_initialized = false;
    double m_alpha;
    muse2::cg::Input<muse2::comp::AggTradeSignal> m_tradeInput;
  };
}