#include <Muse2/Common/XMLConfig.hpp>
#include <Muse2/Engine/Controller.hpp>
#include <Muse2/StdSig/FloatSignal.hpp>
#include <Muse2/StdSig/PositionSignal.hpp>
#include <Muse2/StdSig/TraderParamsSignal.hpp>

#include <cmath>
#include <exception>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>

namespace
{
  using muse2::Clock;
  using muse2::NanoTimestamp;
  using muse2::SigName;
  using muse2::StartupMode;
  using muse2::Symbol;
  using muse2::SymbolVenueIndex;
  using muse2::XMLConfig;
  using muse2::comp::FloatSignal;
  using muse2::comp::PositionSignal;
  using muse2::comp::TraderParamsSignal;

  void require(bool cond, const std::string& msg)
  {
    if (!cond)
      throw std::runtime_error(msg);
  }

  void requireApprox(double actual, double expected, double eps, const std::string& msg)
  {
    if (!(std::isfinite(actual) && std::isfinite(expected)))
      throw std::runtime_error(msg + " (non-finite)");

    if (std::abs(actual - expected) > eps)
    {
      std::ostringstream os;
      os << msg << " (actual=" << actual << ", expected=" << expected << ", eps=" << eps << ")";
      throw std::runtime_error(os.str());
    }
  }

  [[nodiscard]] std::optional<double> getParam(const TraderParamsSignal& sig, const char* key)
  {
    for (uint8_t i = 0; i < sig.count; ++i)
    {
      if (std::string_view(sig.keys[i].str) == key)
        return sig.values[i];
    }
    return std::nullopt;
  }
}

int main()
{
  try
  {
    constexpr auto XML = R"(
<Muse2 BulletTime='yes' RunDate='2021-01-15'>
  <PriceBook/>
  <Tables>
    <Table Name='Symbols' Index='Symbol'>
      <CSV Columns='symbol:string,period:double'>
        <Row>BTCUSDT,1</Row>
        <Row>ETHUSDT,1</Row>
      </CSV>
    </Table>
  </Tables>

  <SymbolTable>
    <Symbols Capacity='2' Table='Symbols:symbol'/>
    <Venues Capacity='1'/>
  </SymbolTable>

  <Caches>
    <Cache>Position</Cache>
    <Cache>FairValueSignal</Cache>
    <Cache>VolatilitySignal</Cache>
    <Cache>MACD</Cache>
    <Cache>BookImbalance</Cache>
    <Cache>RVB10</Cache>
    <Cache>RVS10</Cache>
  </Caches>

  <Nodes>
    <Dummy/>
    <Trader
      Symbols='ETHUSDT'
      VolMult='1.0'
      VolIntercept='0.002'
      BTCUSDTMACDCoeff='2.0'
      PositionLimit='1.0'
      OrderSize='0.01'
      OutputParamsSig='TraderParams'/>
    <OrderManager Host='' Port='' APIKey='' Secret='' InputOrdSig='OrdReq'/>
  </Nodes>
</Muse2>
)";

    XMLConfig xmlConfig(XML);
    muse2::Controller controller("trader-btc-macd-fairvalue-test", StartupMode::FORCE_NEW, xmlConfig);
    muse2::Engine& engine = controller;
    auto& alloc = engine.getSigAllocator();
    auto& symbolTable = engine.getSymbolTable();

    const auto btcIdx = symbolTable.lookupSymbolIndex(Symbol("BTCUSDT"));
    const auto ethIdx = symbolTable.lookupSymbolIndex(Symbol("ETHUSDT"));
    require(btcIdx.ok(), "BTCUSDT not found in SymbolTable");
    require(ethIdx.ok(), "ETHUSDT not found in SymbolTable");

    const auto btcSvi = symbolTable.toVenuelessSymbolVenueIndex(btcIdx);
    const auto ethSvi = symbolTable.toVenuelessSymbolVenueIndex(ethIdx);

    auto fairValuePub = engine.registerSignal<FloatSignal>(nullptr, SigName("FairValueSignal"));
    auto volatilityPub = engine.registerSignal<FloatSignal>(nullptr, SigName("VolatilitySignal"));
    auto macdPub = engine.registerSignal<FloatSignal>(nullptr, SigName("MACD"));
    auto positionPub = engine.registerSignal<PositionSignal>(nullptr, SigName("Position"));

    std::optional<TraderParamsSignal> lastParams;
    engine.subscribe<TraderParamsSignal>(
        nullptr,
        SigName("TraderParams"),
        [&lastParams, ethSvi](const SigName&, SymbolVenueIndex symbolVenueIndex, const muse2::SharedSig<TraderParamsSignal>& sigPtr) {
          if (symbolVenueIndex == ethSvi)
            lastParams = *sigPtr;
          return true;
        });

    controller.start();

    const NanoTimestamp t0 = engine.getClock().startOfDay();

    fairValuePub.publish(ethSvi, alloc.makeShared<FloatSignal>(t0 + Clock::Duration(1), 2000.0));
    volatilityPub.publish(ethSvi, alloc.makeShared<FloatSignal>(t0 + Clock::Duration(2), 0.01));
    volatilityPub.publish(btcSvi, alloc.makeShared<FloatSignal>(t0 + Clock::Duration(3), 0.005));
    macdPub.publish(btcSvi, alloc.makeShared<FloatSignal>(t0 + Clock::Duration(4), 50.0));
    positionPub.publish(ethSvi, alloc.makeShared<PositionSignal>(t0 + Clock::Duration(5), 0.0, 0.0));

    require(lastParams.has_value(), "Did not receive TraderParams output");

    const auto fairValueBase = getParam(*lastParams, "fairValueBase");
    const auto btcMacd = getParam(*lastParams, "btcMacd");
    const auto btcMacdCoeff = getParam(*lastParams, "btcMacdCoeff");
    const auto btcMacdAdj = getParam(*lastParams, "btcMacdAdj");
    const auto fairValue = getParam(*lastParams, "fairValue");
    const auto volIntercept = getParam(*lastParams, "volIntercept");
    const auto pricingVol = getParam(*lastParams, "pricingVol");
    const auto volAdj = getParam(*lastParams, "volAdj");

    require(fairValueBase.has_value(), "fairValueBase missing from TraderParams");
    require(btcMacd.has_value(), "btcMacd missing from TraderParams");
    require(btcMacdCoeff.has_value(), "btcMacdCoeff missing from TraderParams");
    require(btcMacdAdj.has_value(), "btcMacdAdj missing from TraderParams");
    require(fairValue.has_value(), "fairValue missing from TraderParams");
    require(volIntercept.has_value(), "volIntercept missing from TraderParams");
    require(pricingVol.has_value(), "pricingVol missing from TraderParams");
    require(volAdj.has_value(), "volAdj missing from TraderParams");

    constexpr double expectedFairValueBase = 2000.0;
    constexpr double expectedBtcMacd = 50.0;
    constexpr double expectedBtcMacdCoeff = 2.0;
    constexpr double expectedBtcMacdAdj = expectedFairValueBase * expectedBtcMacdCoeff * (expectedBtcMacd * 1.0e-4);
    constexpr double expectedFairValue = expectedFairValueBase + expectedBtcMacdAdj;
    constexpr double expectedVolIntercept = 0.002;
    constexpr double expectedPricingVol = 0.01 + expectedVolIntercept;
    constexpr double expectedVolAdj = expectedFairValue * expectedPricingVol;

    requireApprox(*fairValueBase, expectedFairValueBase, 1e-12, "fairValueBase mismatch");
    requireApprox(*btcMacd, expectedBtcMacd, 1e-12, "btcMacd mismatch");
    requireApprox(*btcMacdCoeff, expectedBtcMacdCoeff, 1e-12, "btcMacdCoeff mismatch");
    requireApprox(*btcMacdAdj, expectedBtcMacdAdj, 1e-12, "btcMacdAdj mismatch");
    requireApprox(*fairValue, expectedFairValue, 1e-12, "fairValue mismatch");
    requireApprox(*volIntercept, expectedVolIntercept, 1e-12, "volIntercept mismatch");
    requireApprox(*pricingVol, expectedPricingVol, 1e-12, "pricingVol mismatch");
    requireApprox(*volAdj, expectedVolAdj, 1e-12, "volAdj mismatch");

    controller.stop();
    std::cout << "OK\n";
    return 0;
  }
  catch (const std::exception& e)
  {
    std::cerr << "TEST FAILED: " << e.what() << "\n";
    return 1;
  }
  catch (...)
  {
    std::cerr << "TEST FAILED: unknown exception\n";
    return 1;
  }
}