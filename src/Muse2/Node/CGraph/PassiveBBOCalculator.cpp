#include "PassiveBBOCalculator.hpp"
#include <Muse2/Common/XMLConfig.hpp>
#include <algorithm>

namespace muse2::cg
{
  PassiveBBOCalculator::PassiveBBOCalculator(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex,
                                             const std::string& input1Name, const std::string& input2Name):
       CGPublishingNode<muse2::comp::BBOSignal>(cgEngine, outSigName, outSymbolVenueIndex),
       m_input1Name(input1Name),
       m_input2Name(input2Name)
  {}

  void PassiveBBOCalculator::onInputsSetup()
  {
    m_input1 = this->template getInput<muse2::comp::BBOSignal>(m_input1Name.c_str(), this->getSymbolVenueIndex());
    m_input2 = this->template getInput<muse2::comp::BBOSignal>(m_input2Name.c_str(), this->getSymbolVenueIndex());
  }

  void PassiveBBOCalculator::onUpdate()
  {
    // Check if either input was updated
    if (m_input1.isUpdated() || m_input2.isUpdated())
    {
      const auto& bbo1 = m_input1.getValue();
      const auto& bbo2 = m_input2.getValue();

      // Get the timestamp from the most recently updated input
      muse2::NanoTimestamp time = m_input1.isUpdated() ? bbo1.h.time : bbo2.h.time;

      // Calculate more passive bid: min(bid1, bid2) - lower bid is less aggressive
      double passiveBid = std::min(bbo1.bid.price, bbo2.bid.price);
      double passiveBidSize = (bbo1.bid.price == passiveBid) ? bbo1.bid.size : bbo2.bid.size;

      // Calculate more passive ask: max(ask1, ask2) - higher ask is less aggressive
      double passiveAsk = std::max(bbo1.ask.price, bbo2.ask.price);
      double passiveAskSize = (bbo1.ask.price == passiveAsk) ? bbo1.ask.size : bbo2.ask.size;

      // Create passive BBO signal
      auto& passiveBBOSig = getValueForWriting();
      passiveBBOSig.h.time = time;
      passiveBBOSig.bid = muse2::PriceSize{passiveBid, passiveBidSize, 0};
      passiveBBOSig.ask = muse2::PriceSize{passiveAsk, passiveAskSize, 0};

      commit();
    }
  }
}

namespace {

  muse2::CGNodeVector createFromConfig(muse2::cg::CGEngine& cgEngine, const tinyxml2::XMLElement& config)
  {
    constexpr auto ATTR_OUTPUT_SIGNAL = "OutputSignal";
    constexpr auto ATTR_INPUT1_NAME = "Input1Name";
    constexpr auto ATTR_INPUT2_NAME = "Input2Name";

    // Parse output signal name from config, default to "PassiveBBO"
    std::string outputSignalName = "PassiveBBO";
    muse2::XMLConfig::parseAttribute(config, ATTR_OUTPUT_SIGNAL, outputSignalName, std::string("PassiveBBO"));

    auto passiveBBOSigName = muse2::SigName(outputSignalName);
    auto symbolVenueCapacity = cgEngine.getEngine().getSymbolTable().getSymbolVenueCapacity();

    // Parse input signal names from config, default to "Input1" and "Input2"
    std::string input1Name = "Input1";
    std::string input2Name = "Input2";
    muse2::XMLConfig::parseAttribute(config, ATTR_INPUT1_NAME, input1Name, std::string("Input1"));
    muse2::XMLConfig::parseAttribute(config, ATTR_INPUT2_NAME, input2Name, std::string("Input2"));

    muse2::CGNodeVector nodeVector;
    nodeVector.reserve(symbolVenueCapacity);

    for (muse2::SymbolVenueIndex symbolVenueIndex = 0; symbolVenueIndex < symbolVenueCapacity; ++symbolVenueIndex)
    {
      nodeVector.emplace_back(std::make_unique<muse2::cg::PassiveBBOCalculator>(
          cgEngine, passiveBBOSigName, symbolVenueIndex, input1Name, input2Name));
    }

    return nodeVector;
  }

  // NOLINTNEXTLINE(cert-err58-cpp)
  REGISTER_CGNODE_BUILDER("CG", "PassiveBBOCalculator", createFromConfig)

}
