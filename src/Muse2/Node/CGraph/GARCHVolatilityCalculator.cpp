#include "GARCHVolatilityCalculator.hpp"
#include <Muse2/Common/XMLConfig.hpp>
#include <cmath>

namespace muse2::cg
{
  GARCHVolatilityCalculator::GARCHVolatilityCalculator(CGEngine& cgEngine, const SigName& outSigName, 
                                                       SymbolVenueIndex outSymbolVenueIndex,
                                                       double omega, double alpha, double beta):
       CGPublishingNode<muse2::comp::FloatSignal>(cgEngine, outSigName, outSymbolVenueIndex),
       m_omega(omega),
       m_alpha(alpha),
       m_beta(beta)
  {
    // Initialize variance with omega to avoid zero variance at start
    m_variance = omega;
  }

  void GARCHVolatilityCalculator::onInputsSetup()
  {
    m_tradeInput = this->template getInput<muse2::comp::AggTradeSignal>("Trade", this->getSymbolVenueIndex());
  }

  void GARCHVolatilityCalculator::onUpdate()
  {
    if (m_tradeInput.isUpdated())
    {
      const auto& tradeSignal = m_tradeInput.getValue();
      double currentPrice = tradeSignal.aggTrade.price;

      if (!m_initialized)
      {
        // Initialize with first trade price
        m_previousPrice = currentPrice;
        m_initialized = true;
      }
      else
      {
        // std::cout << currentPrice <<"/" << m_previousPrice << std::endl;
        // Calculate log return: r_t = ln(P_t / P_{t-1})
        double logReturn = 0.0;
        if (m_previousPrice > 0.0)
        {
          logReturn = std::log(currentPrice / m_previousPrice);
        }

        // Square of return (shock)
        double squaredReturn = logReturn * logReturn;

        // Update GARCH variance: σ²_t = ω + α * ε²_{t-1} + β * σ²_{t-1}
        m_variance = m_omega + m_alpha * squaredReturn + m_beta * m_variance;

        // Ensure variance stays positive (numerical stability)
        if (m_variance < 0.0)
        {
          m_variance = 0.0;
        }

        // Volatility is the square root of variance: σ_t = √(σ²_t)
        double volatility = std::sqrt(m_variance);

        // Publish the volatility value
        publish(tradeSignal.h.time, volatility);
      }

      m_previousPrice = currentPrice;
    }
  }
}

namespace {

  muse2::CGNodeVector createFromConfig(muse2::cg::CGEngine& cgEngine, const tinyxml2::XMLElement& config)
  {
    constexpr auto GARCH_OUTPUT_SIGNAL = "GARCHVolatility";
    constexpr auto ATTR_GARCH_OMEGA = "Omega";
    constexpr auto ATTR_GARCH_ALPHA = "Alpha";
    constexpr auto ATTR_GARCH_BETA = "Beta";

    auto garchSigName = muse2::SigName(GARCH_OUTPUT_SIGNAL);
    auto symbolVenueCapacity = cgEngine.getEngine().getSymbolTable().getSymbolVenueCapacity();

    // Parse GARCH parameters from config
    // Default to common values: omega=0.0001, alpha=0.1, beta=0.8
    double omega = 0.0001;
    double alpha = 0.1;
    double beta = 0.8;
    
    muse2::XMLConfig::parseAttribute(config, ATTR_GARCH_OMEGA, omega, 0.000);
    muse2::XMLConfig::parseAttribute(config, ATTR_GARCH_ALPHA, alpha, 0.2);
    muse2::XMLConfig::parseAttribute(config, ATTR_GARCH_BETA, beta, 0.8);

    muse2::CGNodeVector nodeVector;
    nodeVector.reserve(symbolVenueCapacity);

    for (muse2::SymbolVenueIndex symbolVenueIndex = 0; symbolVenueIndex < symbolVenueCapacity; ++symbolVenueIndex)
    {
      nodeVector.emplace_back(std::make_unique<muse2::cg::GARCHVolatilityCalculator>(
          cgEngine, garchSigName, symbolVenueIndex, omega, alpha, beta));
    }

    return nodeVector;
  }

  // NOLINTNEXTLINE(cert-err58-cpp)
  REGISTER_CGNODE_BUILDER("CG", "GARCHVolatilityCalculator", createFromConfig)

}
