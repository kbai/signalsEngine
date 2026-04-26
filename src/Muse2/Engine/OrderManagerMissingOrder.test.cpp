#include <Muse2/Common/XMLConfig.hpp>
#include <Muse2/Engine/Controller.hpp>
#include <Muse2/Node/OrderManager.hpp>

#include <binapi/errors.hpp>

#include <cmath>
#include <exception>
#include <iostream>
#include <sstream>
#include <string>

namespace
{
  using muse2::Side;
  using muse2::StartupMode;
  using muse2::Symbol;
  using muse2::TradingOrder;
  using muse2::XMLConfig;
  using muse2::comp::OrderManager;

  void require(bool cond, const std::string& msg)
  {
    if (!cond)
      throw std::runtime_error(msg);
  }

  void requireApprox(double actual, double expected, double eps, const std::string& msg)
  {
    if (std::abs(actual - expected) > eps)
    {
      std::ostringstream os;
      os << msg << " (actual=" << actual << ", expected=" << expected << ", eps=" << eps << ")";
      throw std::runtime_error(os.str());
    }
  }
}

namespace muse2::comp
{
  struct OrderManagerMissingOrderTestAccess
  {
    static bool shouldForgetMissingOrder(const OrderManager& orderManager, int errorCode)
    {
      return orderManager.shouldForgetMissingOrder(errorCode);
    }

    static void removeOrderFromLocalState(OrderManager& orderManager, SymbolVenueIndex symbolVenueIndex, TradingOrder& order)
    {
      orderManager.removeOrderFromLocalState(symbolVenueIndex, order);
    }
  };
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
        <Row>ETHUSDT,1</Row>
      </CSV>
    </Table>
  </Tables>

  <SymbolTable>
    <Symbols Capacity='1' Table='Symbols:symbol'/>
    <Venues Capacity='1'/>
  </SymbolTable>

  <Nodes>
    <OrderManager Host='' Port='' APIKey='' Secret='' InputOrdSig='OrdReq'/>
  </Nodes>
</Muse2>
)";

    XMLConfig xmlConfig(XML);
    muse2::Controller controller("order-manager-missing-order-test", StartupMode::FORCE_NEW, xmlConfig);
    muse2::Engine& engine = controller;

    auto* orderManager = reinterpret_cast<OrderManager*>(engine.getNodeByName("OrderManager"));
    require(orderManager != nullptr, "OrderManager node not found");

    require(
      muse2::comp::OrderManagerMissingOrderTestAccess::shouldForgetMissingOrder(
        *orderManager, static_cast<int>(binapi::rest::e_error::CANCEL_REJECTED)),
        "Expected CANCEL_REJECTED to be treated as missing order");
    require(
      muse2::comp::OrderManagerMissingOrderTestAccess::shouldForgetMissingOrder(
        *orderManager, static_cast<int>(binapi::rest::e_error::NO_SUCH_ORDER)),
        "Expected NO_SUCH_ORDER to be treated as missing order");
    require(
      !muse2::comp::OrderManagerMissingOrderTestAccess::shouldForgetMissingOrder(
        *orderManager, static_cast<int>(binapi::rest::e_error::INVALID_TIMESTAMP)),
        "Unexpected missing-order classification for INVALID_TIMESTAMP");

    const auto symbolIndex = engine.getSymbolTable().lookupSymbolIndex(Symbol("ETHUSDT"));
    require(symbolIndex.ok(), "ETHUSDT not found in SymbolTable");
    const auto symbolVenueIndex = engine.getSymbolTable().toVenuelessSymbolVenueIndex(symbolIndex);

    TradingOrder order;
    order.orderId = "test-order";
    order.exchOid = 123456;
    order.side = Side::BUY;
    order.quantity = 5.0;
    order.cumQty = 2.0;

    auto& openPos = orderManager->getOpenPos(symbolVenueIndex, order.side);
    openPos = 10.0;

    muse2::comp::OrderManagerMissingOrderTestAccess::removeOrderFromLocalState(*orderManager, symbolVenueIndex, order);

    requireApprox(openPos, 7.0, 1e-12, "removeOrderFromLocalState did not decrement open position");
    require(order.orderId.empty(), "removeOrderFromLocalState did not clear orderId");
    require(order.exchOid == 0, "removeOrderFromLocalState did not clear exchOid");

    muse2::comp::OrderManagerMissingOrderTestAccess::removeOrderFromLocalState(*orderManager, symbolVenueIndex, order);
    requireApprox(openPos, 7.0, 1e-12, "Cleared order should not change open position on second removal");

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