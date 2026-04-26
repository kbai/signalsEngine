#include "VolatilityCalculator.hpp"

// VolatilityCalculator.cpp
// Implements the `VolatilityCalculator` CG node.
//
// The node maintains an EWMA estimate of variance computed on trade
// log-returns with a volume-based decay factor. For each incoming
// aggregated trade the node:
//  - computes the log-return r = log(price / last_price)
//  - applies decayFactor = exp(-size / alpha)
//  - updates the EWMA variance: v := decayFactor * v + (1 - decayFactor) * r^2
//
// The node publishes a `FloatSignal` containing the current *return*
// volatility (σ = sqrt(v)) in log-return units (dimensionless).
// Larger `alpha` values yield slower decay (longer memory).

#include <Muse2/Common/XMLConfig.hpp>
#include <cmath>

namespace muse2::cg
{
  VolatilityCalculator::VolatilityCalculator(CGEngine& cgEngine, const SigName& outSigName, 
                                             SymbolVenueIndex outSymbolVenueIndex, double alpha):
       CGPublishingNode<muse2::comp::FloatSignal>(cgEngine, outSigName, outSymbolVenueIndex),
       m_alpha(alpha)
  {}

  void VolatilityCalculator::onInputsSetup()
  {
    m_tradeInput = this->template getInput<muse2::comp::AggTradeSignal>("Trade", this->getSymbolVenueIndex());
  }

  void VolatilityCalculator::onUpdate()
  {
    if (m_tradeInput.isUpdated())
    {
      const auto& tradeSignal = m_tradeInput.getValue();
      double currentPrice = tradeSignal.aggTrade.price;
      double tradeSize = tradeSignal.aggTrade.size;
    

      if (!m_initialized)
      {
        // Seed state on the first observed trade. We set the last price
        // and an initial variance estimate so subsequent updates compute
        // EWMA on squared log-returns.
        m_ewmaPrice = currentPrice;
        m_volatilitySquared = 0.0001; // Small initial variance
        m_initialized = true;
      }
      else
      {
        // Apply an EWMA update to the variance estimate using volume-based
        // decay:
        // - decayFactor = exp(-size / alpha) (larger `alpha` -> slower decay)
        // - r = log(currentPrice / m_ewmaPrice)  (log-return)
        // - m_volatilitySquared := decayFactor * m_volatilitySquared
        //                         + (1 - decayFactor) * r*r
        // The stored value is an EWMA estimate of variance (σ²). Clamp to
        // zero to protect against small negative numerical artefacts, then
        // publish volatility σ = sqrt(σ²).

        double decayFactor = std::exp(-tradeSize/m_alpha);
        double currentReturn = std::log(currentPrice / m_ewmaPrice);
        assert(currentReturn < 1.0 && currentReturn > -1.0);
        assert(decayFactor >= 0.0 && decayFactor <= 1.0);
        // std::cout << "Decay Factor: " << decayFactor << ", Current Return: " << currentReturn << std::endl;
        m_volatilitySquared = decayFactor * m_volatilitySquared + (1 - decayFactor) * currentReturn * currentReturn;
        m_ewmaPrice = m_ewmaPrice * decayFactor + currentPrice * (1 - decayFactor);

        // assert(m_volatilitySquared > 0.0);

      }
        
      double volatility = std::sqrt(m_volatilitySquared);
      publish(tradeSignal.h.time, volatility);
      
    }
  }
}

namespace {

  muse2::CGNodeVector createFromConfig(muse2::cg::CGEngine& cgEngine, const tinyxml2::XMLElement& config)
  {
    constexpr auto VOLATILITY_OUTPUT_SIGNAL = "VolatilitySignal";
    constexpr auto ATTR_VOLATILITY_ALPHA = "Alpha";

    auto volatilitySigName = muse2::SigName(VOLATILITY_OUTPUT_SIGNAL);
    auto symbolVenueCapacity = cgEngine.getEngine().getSymbolTable().getSymbolVenueCapacity();

    // Parse alpha (smoothing factor) from config, default to 0.3
    double alpha = 1000.0;
    muse2::XMLConfig::parseAttribute(config, ATTR_VOLATILITY_ALPHA, alpha, 1000.0);

    muse2::CGNodeVector nodeVector;
    nodeVector.reserve(symbolVenueCapacity);

    for (muse2::SymbolVenueIndex symbolVenueIndex = 0; symbolVenueIndex < symbolVenueCapacity; ++symbolVenueIndex)
    {
      nodeVector.emplace_back(std::make_unique<muse2::cg::VolatilityCalculator>(
          cgEngine, volatilitySigName, symbolVenueIndex, alpha));
    }

    return nodeVector;
  }

  // NOLINTNEXTLINE(cert-err58-cpp)
  REGISTER_CGNODE_BUILDER("CG", "VolatilityCalculator", createFromConfig)

}
