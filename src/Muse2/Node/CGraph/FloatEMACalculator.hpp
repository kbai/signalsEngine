#pragma once

#include <Muse2/Common/CGraph/CGPublishingNode.hpp>
#include <Muse2/StdSig/FloatSignal.hpp>

namespace muse2::cg
{
  // Subscribes to a FloatSignal and publishes an EMA of its value.
  // EMA update: ema := alpha * x + (1 - alpha) * ema
  class FloatEMACalculator final : public muse2::cg::CGPublishingNode<muse2::comp::FloatSignal>
  {
  public:
    FloatEMACalculator(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex,
        const SigName& inputSigName, double alpha);

    ~FloatEMACalculator() final = default;
    FloatEMACalculator(const FloatEMACalculator& /*o*/) = delete;
    FloatEMACalculator(FloatEMACalculator&& /*o*/) noexcept = delete;
    FloatEMACalculator& operator=(const FloatEMACalculator& /*o*/) = delete;
    FloatEMACalculator& operator=(FloatEMACalculator&& /*o*/) noexcept = delete;

    void onInputsSetup() final;
    void onUpdate() final;

  private:
    SigName m_inputSigName;
    double m_alpha;

    bool m_initialized = false;
    double m_ema = 0.0;

    muse2::cg::Input<muse2::comp::FloatSignal> m_input;
  };

} // namespace muse2::cg
