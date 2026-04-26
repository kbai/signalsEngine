#pragma once
#include <Muse2/StdSig/BBOSignal.hpp>
#include <Muse2/Common/CGraph/CGPublishingNode.hpp>

namespace muse2::cg
{
  // Passive BBO Calculator: Takes two BBOSignal inputs and calculates the more passive bid and ask
  // More passive = lower bid price, higher ask price (wider spread, less aggressive)
  class PassiveBBOCalculator final : public muse2::cg::CGPublishingNode<muse2::comp::BBOSignal>
  {
  public:
    PassiveBBOCalculator(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex,
                         const std::string& input1Name = "Input1", const std::string& input2Name = "Input2");
    ~PassiveBBOCalculator() final = default;
    PassiveBBOCalculator(const PassiveBBOCalculator& /*o*/) = delete;
    PassiveBBOCalculator(PassiveBBOCalculator&& /*o*/) noexcept = delete;
    PassiveBBOCalculator& operator=(const PassiveBBOCalculator& /*o*/) = delete;
    PassiveBBOCalculator& operator=(PassiveBBOCalculator&& /*o*/) noexcept = delete;

    void onInputsSetup() final;

    void onUpdate() final;

  private:
    std::string m_input1Name;
    std::string m_input2Name;
    muse2::cg::Input<muse2::comp::BBOSignal> m_input1;
    muse2::cg::Input<muse2::comp::BBOSignal> m_input2;
  };
}
