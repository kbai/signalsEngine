#include "CurveBuilder.hpp"

namespace muse2_rates::cgnode::short_term_interest_rate_curve
{
  muse2::CGNodeVector createFromConfig(muse2::cg::CGEngine& cgEngine, const tinyxml2::XMLElement& config)
  {
    auto curveWorkerPtr = std::make_shared<CurveWorker>(cgEngine);
    curveWorkerPtr->initialize(config);

    constexpr auto STIR_CURVE_VALUE_SIG_NAME = "STIRCurveValue";
    constexpr auto STIR_CURVE_LIQIDITY_MID_SIG_NAME = "STIRLiquidityMid";
    constexpr auto ATTR_CURVE_VALUE_TICK_RATIO_THROTTLE_MARGIN = "CurveValueTickRatioThrottleMargin";
    constexpr auto ATTR_LIQUIDITY_MID_TICK_RATIO_THROTTLE_MARGIN = "LiquidityMidTickRatioThrottleMargin";
    constexpr auto ATTR_TICK_SIZES_TABLE = "TickSizesTable";

    auto curveValueSigName = muse2::SigName(STIR_CURVE_VALUE_SIG_NAME);
    auto curveLiquidityMidSigName = muse2::SigName(STIR_CURVE_LIQIDITY_MID_SIG_NAME);

    auto symbolVenueCapacity = cgEngine.getEngine().getSymbolTable().getSymbolVenueCapacity();

    muse2::CGNodeVector nodeVector;
    nodeVector.reserve(symbolVenueCapacity);

    double curveValueTickRatioThrottleMargin{0};
    muse2::XMLConfig::parseAttribute(
        config, ATTR_CURVE_VALUE_TICK_RATIO_THROTTLE_MARGIN, curveValueTickRatioThrottleMargin, 0.0);

    double liquidityMidTickRatioThrottleMargin{0};
    muse2::XMLConfig::parseAttribute(
        config, ATTR_LIQUIDITY_MID_TICK_RATIO_THROTTLE_MARGIN, liquidityMidTickRatioThrottleMargin, 0.0);

    muse2::TableSpec tickSizesTableSpec;
    muse2::XMLConfig::parseAttribute(config, ATTR_TICK_SIZES_TABLE, tickSizesTableSpec);

    auto tickSizeColumn = cgEngine.getEngine()
                              .getSymbolVenueIndexedTable(tickSizesTableSpec.tableName)
                              .getColumnHandle<double>(tickSizesTableSpec);

    for (muse2::SymbolVenueIndex symbolVenueIndex = 0; symbolVenueIndex < symbolVenueCapacity; ++symbolVenueIndex)
    {
      using muse2::cg::AbsDiffThrottler;
      using muse2::cg::NonThrottler;

      if (curveValueTickRatioThrottleMargin != 0.0)
      {
        nodeVector.emplace_back(std::make_unique<CurveValue<AbsDiffThrottler>>(cgEngine, curveValueSigName,
            symbolVenueIndex, curveWorkerPtr,
            AbsDiffThrottler(curveValueTickRatioThrottleMargin * tickSizeColumn[symbolVenueIndex])));
      }
      else
      {
        nodeVector.emplace_back(
            std::make_unique<CurveValue<NonThrottler>>(cgEngine, curveValueSigName, symbolVenueIndex, curveWorkerPtr));
      }

      if (liquidityMidTickRatioThrottleMargin != 0.0)
      {
        nodeVector.emplace_back(std::make_unique<CurveLiquidityMid<AbsDiffThrottler>>(cgEngine,
            curveLiquidityMidSigName, symbolVenueIndex, curveWorkerPtr,
            AbsDiffThrottler(liquidityMidTickRatioThrottleMargin * tickSizeColumn[symbolVenueIndex])));
      }
      else
      {
        nodeVector.emplace_back(std::make_unique<CurveLiquidityMid<NonThrottler>>(
            cgEngine, curveLiquidityMidSigName, symbolVenueIndex, curveWorkerPtr));
      }
    }

    return nodeVector;
  }

  // NOLINTNEXTLINE(cert-err58-cpp)
  REGISTER_CGNODE_BUILDER("rates", "ShortTermInterestRateCurve", createFromConfig)

} // namespace muse2_rates::cgnode::short_term_interest_rate_curve
