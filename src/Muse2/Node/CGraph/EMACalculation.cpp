#include "EMACalculation.hpp"
#include <Muse2/Common/XMLConfig.hpp>

namespace muse2::cg
{
  EMACalculation::EMACalculation(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex, double alpha):
       CGPublishingNode<muse2::comp::FloatSignal>(cgEngine, outSigName, outSymbolVenueIndex),
       m_alpha(alpha)
  {}

  void EMACalculation::onInputsSetup()
  {
    m_tradeInput = this->template getInput<muse2::comp::AggTradeSignal>("Trade", this->getSymbolVenueIndex());
  }

  void EMACalculation::onUpdate()
  {
    if (m_tradeInput.isUpdated())
    {
      const auto& tradeSignal = m_tradeInput.getValue();
      double currentPrice = tradeSignal.aggTrade.price;
      double tradeSize = tradeSignal.aggTrade.size;

      if (!m_initialized)
      {
        // Initialize with first trade: accumulatedVolumePrice = price * size, accumulatedVolume = size
        m_ewmaPrice = currentPrice;
        m_initialized = true;
      }
      else
      {
        // Update with exponential decay and volume weighting:
        // accumulatedVolumePrice = alpha * accumulatedVolumePrice + tradeSize * tradePrice
        // accumulatedVolume = alpha * accumulatedVolume + tradeSize
        // VWEMA = accumulatedVolumePrice / accumulatedVolume
        double DecayFactor = std::exp(-tradeSize/m_alpha);
        assert(DecayFactor >= 0.0 && DecayFactor <= 1.0);
        m_ewmaPrice = DecayFactor * m_ewmaPrice + (1 - DecayFactor) * currentPrice;
      }

      // Compute volume-weighted exponential moving average
      // Publish the updated volume-weighted EMA value
      publish(tradeSignal.h.time, m_ewmaPrice);
    }
  }


  muse2::CGNodeVector createFromConfig(muse2::cg::CGEngine& cgEngine, const tinyxml2::XMLElement& config)
  {
    constexpr auto EMA_OUTPUT_SIGNAL = "FairValueSignal";
    constexpr auto ATTR_EMA_ALPHA = "Alpha";
    constexpr auto ATTR_OUTPUT_SIGNAL = "OutputSignal";

    std::string outputSignalName = EMA_OUTPUT_SIGNAL;
    muse2::XMLConfig::parseAttribute(config, ATTR_OUTPUT_SIGNAL, outputSignalName, std::string(EMA_OUTPUT_SIGNAL));
    auto emaSigName = muse2::SigName(outputSignalName);
    auto symbolVenueCapacity = cgEngine.getEngine().getSymbolTable().getSymbolVenueCapacity();

    // Parse alpha (smoothing factor) from config, default to 0.3
    double alpha = 100.0;
    muse2::XMLConfig::parseAttribute(config, ATTR_EMA_ALPHA, alpha, 100.0);

    muse2::CGNodeVector nodeVector;
    nodeVector.reserve(symbolVenueCapacity);

    for (muse2::SymbolVenueIndex symbolVenueIndex = 0; symbolVenueIndex < symbolVenueCapacity; ++symbolVenueIndex)
    {
      nodeVector.emplace_back(std::make_unique<EMACalculation>(cgEngine, emaSigName, symbolVenueIndex, alpha));
    }

    return nodeVector;
  }

  // NOLINTNEXTLINE(cert-err58-cpp)
  REGISTER_CGNODE_BUILDER("CG", "EMACalculation", createFromConfig)

}
