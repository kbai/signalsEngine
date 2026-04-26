#include "SumCalculator.hpp"
#include <Muse2/Common/XMLConfig.hpp>

namespace muse2::cg
{
  SumCalculator::SumCalculator(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex,
                               const std::string& input1Name, const std::string& input2Name):
       CGPublishingNode<muse2::comp::BBOSignal>(cgEngine, outSigName, outSymbolVenueIndex),
       m_input1Name(input1Name),
       m_input2Name(input2Name)
  {}

  void SumCalculator::onInputsSetup()
  {
    m_input1 = this->template getInput<muse2::comp::FloatSignal>(m_input1Name.c_str(), this->getSymbolVenueIndex());
    m_input2 = this->template getInput<muse2::comp::FloatSignal>(m_input2Name.c_str(), this->getSymbolVenueIndex());
  }

  void SumCalculator::onUpdate()
  {
    // Check if either input was updated
    if (m_input1.isUpdated() || m_input2.isUpdated())
    {
      double value1 = m_input1.getValue().value;
      double value2 = m_input2.getValue().value;

      // Get the timestamp from the most recently updated input
      muse2::NanoTimestamp time = m_input1.isUpdated() ? m_input1.getValue().h.time : m_input2.getValue().h.time;

      // Create BBOSignal with sum as bid price, zero as ask price, unit sizes
      auto& bboSig = getValueForWriting();
      bboSig.h.time = time;
      bboSig.bid = muse2::PriceSize{value1 - value2, 1, 0};
      bboSig.ask = muse2::PriceSize{value1 + value2, 1, 0};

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

    // Parse output signal name from config, default to "SumSignal"
    std::string outputSignalName = "SumSignal";
    muse2::XMLConfig::parseAttribute(config, ATTR_OUTPUT_SIGNAL, outputSignalName, std::string("SumSignal"));

    auto sumSigName = muse2::SigName(outputSignalName);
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
      nodeVector.emplace_back(std::make_unique<muse2::cg::SumCalculator>(
          cgEngine, sumSigName, symbolVenueIndex, input1Name, input2Name));
    }

    return nodeVector;
  }

  // NOLINTNEXTLINE(cert-err58-cpp)
  REGISTER_CGNODE_BUILDER("CG", "SumCalculator", createFromConfig)

}
