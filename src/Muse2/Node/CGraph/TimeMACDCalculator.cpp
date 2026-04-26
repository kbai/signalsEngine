#include "TimeMACDCalculator.hpp"

#include <Muse2/Common/XMLConfig.hpp>

#include <cassert>
#include <cmath>

namespace muse2::cg
{
  TimeMACDCalculator::TimeMACDCalculator(CGEngine& cgEngine, const SigName& outSigName,
      SymbolVenueIndex outSymbolVenueIndex, SigName inputShortSig, SigName inputLongSig)
    : CGPublishingNode<muse2::comp::FloatSignal>(cgEngine, outSigName, outSymbolVenueIndex),
      m_inputShortSig(inputShortSig),
      m_inputLongSig(inputLongSig)
  {}

  void TimeMACDCalculator::onInputsSetup()
  {
    m_shortInput = this->template getInput<muse2::comp::FloatSignal>(m_inputShortSig, this->getSymbolVenueIndex());
    m_longInput = this->template getInput<muse2::comp::FloatSignal>(m_inputLongSig, this->getSymbolVenueIndex());
  }

  void TimeMACDCalculator::onUpdate()
  {
    // Only compute when both EMAs update so they're aligned.
    if (!m_shortInput.isUpdated() || !m_longInput.isUpdated())
      return;

    const auto& shortSig = m_shortInput.getValue();
    const auto& longSig = m_longInput.getValue();
    const double shortEma = shortSig.value;
    const double longEma = longSig.value;

    double macd = 0.0;
    if (shortEma > 0.0 && longEma > 0.0)
      macd = 10000.0 * std::log(shortEma / longEma);

    // Use the short signal time (they should be aligned).
    publish(shortSig.h.time, macd);
  }
}

namespace
{
  muse2::CGNodeVector createFromConfig(muse2::cg::CGEngine& cgEngine, const tinyxml2::XMLElement& config)
  {
    constexpr auto DEFAULT_OUTPUT_SIGNAL = "MACD";
    constexpr auto ATTR_OUTPUT_SIGNAL = "OutputSignal";
    constexpr auto ATTR_INPUT_SHORT_SIG = "InputShortSig";
    constexpr auto ATTR_INPUT_LONG_SIG = "InputLongSig";

    std::string outputSignalName = DEFAULT_OUTPUT_SIGNAL;
    muse2::XMLConfig::parseAttribute(config, ATTR_OUTPUT_SIGNAL, outputSignalName, std::string(DEFAULT_OUTPUT_SIGNAL));
    auto outSigName = muse2::SigName(outputSignalName);

    muse2::SigName inputShortSig("EMA10");
    muse2::SigName inputLongSig("FairValueSignal");
    muse2::XMLConfig::parseAttribute(config, ATTR_INPUT_SHORT_SIG, inputShortSig, muse2::SigName("EMA10"));
    muse2::XMLConfig::parseAttribute(config, ATTR_INPUT_LONG_SIG, inputLongSig, muse2::SigName("FairValueSignal"));

    const auto symbolVenueCapacity = cgEngine.getEngine().getSymbolTable().getSymbolVenueCapacity();
    muse2::CGNodeVector nodeVector;
    nodeVector.reserve(symbolVenueCapacity);

    for (muse2::SymbolVenueIndex symbolVenueIndex = 0; symbolVenueIndex < symbolVenueCapacity; ++symbolVenueIndex)
    {
      nodeVector.emplace_back(std::make_unique<muse2::cg::TimeMACDCalculator>(
          cgEngine, outSigName, symbolVenueIndex, inputShortSig, inputLongSig));
    }

    return nodeVector;
  }

  // NOLINTNEXTLINE(cert-err58-cpp)
  REGISTER_CGNODE_BUILDER("CG", "TimeMACDCalculator", createFromConfig)
}
