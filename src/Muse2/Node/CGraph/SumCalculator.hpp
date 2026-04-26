#pragma once
#include <Muse2/StdSig/FloatSignal.hpp>
#include <Muse2/StdSig/BBOSignal.hpp>
#include <Muse2/Common/CGraph/CGPublishingNode.hpp>

namespace muse2::cg
{
  // Sum Calculator: Takes two FloatSignal inputs and sums them
  // Publishes result as BBOSignal (with sum value in bid price)
  class SumCalculator final : public muse2::cg::CGPublishingNode<muse2::comp::BBOSignal>
  {
  public:
    SumCalculator(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex,
                  const std::string& input1Name = "Input1", const std::string& input2Name = "Input2");
    ~SumCalculator() final = default;
    SumCalculator(const SumCalculator& /*o*/) = delete;
    SumCalculator(SumCalculator&& /*o*/) noexcept = delete;
    SumCalculator& operator=(const SumCalculator& /*o*/) = delete;
    SumCalculator& operator=(SumCalculator&& /*o*/) noexcept = delete;

    void onInputsSetup() final;

    void onUpdate() final;

  private:
    std::string m_input1Name;
    std::string m_input2Name;
    muse2::cg::Input<muse2::comp::FloatSignal> m_input1;
    muse2::cg::Input<muse2::comp::FloatSignal> m_input2;
  };
}
