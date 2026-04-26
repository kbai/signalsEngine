#include "TimeVolatilityCalculator.hpp"

#include <Muse2/Common/XMLConfig.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <chrono>

namespace muse2::cg
{
  TimeVolatilityCalculator::TimeVolatilityCalculator(CGEngine& cgEngine, const SigName& outSigName,
      SymbolVenueIndex outSymbolVenueIndex, double tauSeconds)
    : CGPublishingNode<muse2::comp::FloatSignal>(cgEngine, outSigName, outSymbolVenueIndex),
      m_tauSeconds(tauSeconds)
  {
    if (!(m_tauSeconds > 0.0))
      m_tauSeconds = 1e-9; // avoid division by zero; effectively "no memory"
  }

  void TimeVolatilityCalculator::onInputsSetup()
  {
    m_tradeInput = this->template getInput<muse2::comp::AggTradeSignal>("Trade", this->getSymbolVenueIndex());
  }

  void TimeVolatilityCalculator::onUpdate()
  {
    if (!m_tradeInput.isUpdated())
      return;

    const auto& tradeSignal = m_tradeInput.getValue();
    const double currentPrice = tradeSignal.aggTrade.price;
    const auto currentTime = tradeSignal.h.time;

    if (!m_initialized)
    {
      m_ewmaPrice = currentPrice;
      m_volatilitySquared = 1e-4;
      m_lastTime = currentTime;
      m_initialized = true;
    }
    else
    {
      auto dt = currentTime - m_lastTime;
      double dtSeconds = std::chrono::duration_cast<std::chrono::duration<double>>(dt).count();
      if (!(dtSeconds >= 0.0))
        dtSeconds = 0.0;

      const double decayFactor = std::exp(-dtSeconds / m_tauSeconds);
      assert(decayFactor >= 0.0 && decayFactor <= 1.0);

      // If ewmaPrice is somehow invalid (e.g. reset), re-seed.
      if (!(m_ewmaPrice > 0.0) || !(currentPrice > 0.0))
      {
        m_ewmaPrice = currentPrice;
        m_volatilitySquared = 1e-4;
      }
      else
      {
        const double currentReturn = std::log(currentPrice / m_ewmaPrice);
        m_volatilitySquared = decayFactor * m_volatilitySquared + (1.0 - decayFactor) * currentReturn * currentReturn;
        m_ewmaPrice = decayFactor * m_ewmaPrice + (1.0 - decayFactor) * currentPrice;
        if (m_volatilitySquared < 0.0)
          m_volatilitySquared = 0.0;
      }

      m_lastTime = currentTime;
    }

    const double volatility = std::sqrt(std::max(0.0, m_volatilitySquared));
    publish(tradeSignal.h.time, volatility);
  }
}

namespace
{
  muse2::CGNodeVector createFromConfig(muse2::cg::CGEngine& cgEngine, const tinyxml2::XMLElement& config)
  {
    constexpr auto DEFAULT_OUTPUT_SIGNAL = "VolatilitySignal";
    constexpr auto ATTR_TAU_SECONDS = "TauSeconds";
    constexpr auto ATTR_OUTPUT_SIGNAL = "OutputSignal";

    std::string outputSignalName = DEFAULT_OUTPUT_SIGNAL;
    muse2::XMLConfig::parseAttribute(config, ATTR_OUTPUT_SIGNAL, outputSignalName, std::string(DEFAULT_OUTPUT_SIGNAL));
    auto outSigName = muse2::SigName(outputSignalName);

    double tauSeconds = 60.0;
    muse2::XMLConfig::parseAttribute(config, ATTR_TAU_SECONDS, tauSeconds, 60.0);

    const auto symbolVenueCapacity = cgEngine.getEngine().getSymbolTable().getSymbolVenueCapacity();
    muse2::CGNodeVector nodeVector;
    nodeVector.reserve(symbolVenueCapacity);

    for (muse2::SymbolVenueIndex symbolVenueIndex = 0; symbolVenueIndex < symbolVenueCapacity; ++symbolVenueIndex)
    {
      nodeVector.emplace_back(std::make_unique<muse2::cg::TimeVolatilityCalculator>(
          cgEngine, outSigName, symbolVenueIndex, tauSeconds));
    }

    return nodeVector;
  }

  // NOLINTNEXTLINE(cert-err58-cpp)
  REGISTER_CGNODE_BUILDER("CG", "TimeVolatilityCalculator", createFromConfig)
}
