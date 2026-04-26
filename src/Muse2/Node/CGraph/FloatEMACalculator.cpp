#include "FloatEMACalculator.hpp"

#include <Muse2/Common/XMLConfig.hpp>

#include <algorithm>
#include <string>

namespace muse2::cg
{
  FloatEMACalculator::FloatEMACalculator(CGEngine& cgEngine, const SigName& outSigName,
      SymbolVenueIndex outSymbolVenueIndex, const SigName& inputSigName, double alpha)
    : CGPublishingNode<muse2::comp::FloatSignal>(cgEngine, outSigName, outSymbolVenueIndex),
      m_inputSigName(inputSigName),
      m_alpha(std::clamp(alpha, 0.0, 1.0))
  {}

  void FloatEMACalculator::onInputsSetup()
  {
    m_input = this->template getInput<muse2::comp::FloatSignal>(m_inputSigName, this->getSymbolVenueIndex());
  }

  void FloatEMACalculator::onUpdate()
  {
    if (!m_input.isUpdated())
    {
      return;
    }

    const auto& in = m_input.getValue();
    const double x = in.value;

    if (!m_initialized)
    {
      m_ema = x;
      m_initialized = true;
    }
    else
    {
      m_ema = m_alpha * x + (1.0 - m_alpha) * m_ema;
    }

    publish(in.h.time, m_ema);
  }

} // namespace muse2::cg

namespace
{
  muse2::CGNodeVector createFromConfig(muse2::cg::CGEngine& cgEngine, const tinyxml2::XMLElement& config)
  {
    constexpr auto ATTR_OUTPUT_SIGNAL = "OutputSignal";
    constexpr auto ATTR_INPUT_SIGNAL = "InputSignal";
    constexpr auto ATTR_ALPHA = "Alpha";

    std::string outputSignalName = "FloatEMA";
    muse2::XMLConfig::parseAttribute(config, ATTR_OUTPUT_SIGNAL, outputSignalName, std::string("FloatEMA"));

    std::string inputSignalName = "Input";
    muse2::XMLConfig::parseAttribute(config, ATTR_INPUT_SIGNAL, inputSignalName, std::string("Input"));

    double alpha = 0.1;
    muse2::XMLConfig::parseAttribute(config, ATTR_ALPHA, alpha, 0.1);
    alpha = std::clamp(alpha, 0.0, 1.0);

    const auto outSigName = muse2::SigName(outputSignalName);
    const auto inSigName = muse2::SigName(inputSignalName);

    auto symbolVenueCapacity = cgEngine.getEngine().getSymbolTable().getSymbolVenueCapacity();

    muse2::CGNodeVector nodeVector;
    nodeVector.reserve(symbolVenueCapacity);

    for (muse2::SymbolVenueIndex symbolVenueIndex = 0; symbolVenueIndex < symbolVenueCapacity; ++symbolVenueIndex)
    {
      nodeVector.emplace_back(
          std::make_unique<muse2::cg::FloatEMACalculator>(cgEngine, outSigName, symbolVenueIndex, inSigName, alpha));
    }

    return nodeVector;
  }

  // NOLINTNEXTLINE(cert-err58-cpp)
  REGISTER_CGNODE_BUILDER("CG", "FloatEMACalculator", createFromConfig)

} // namespace
