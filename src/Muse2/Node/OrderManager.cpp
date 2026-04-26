#include "OrderManager.hpp"
#include <Muse2/Util/Sys.hpp> 
#include <Muse2/Common/MarketDataIO.hpp>
#include <binapi/errors.hpp>


namespace muse2::comp
{
    OrderManager::OrderManager(Engine &engine, const tinyxml2::XMLElement &config):
    NodeBase(engine,config),
    m_orderMap(m_symbolTable.getSymbolCapacity()),
    m_openPos(m_symbolTable.getSymbolCapacity()),
    m_openOrderCount(m_symbolTable.getSymbolCapacity())
    {
        SigName inputOrdSigName;
        SigName exchOrdSigName;
        uint32_t ringBufferCapacity;
      uint32_t newOrderRecvWindowMs;

        constexpr uint32_t DEFAULT_RING_BUFFER_CAPACITY = 2048;
        XMLConfig::parseAttribute(config, "AsyncCapacity", ringBufferCapacity, DEFAULT_RING_BUFFER_CAPACITY);
        m_ringBuffer = RingBuffer(ringBufferCapacity);
         // XMLConfig::parseAttribute(config, "IsFuture", m_isFuture, uint64_t(0));
        XMLConfig::parseAttribute(config, "Host", m_host, std::string(""));
        XMLConfig::parseAttribute(config, "Port", m_port, std::string(""));
        // XMLConfig::parseAttribute(config, "WSHost", m_wshost, std::string("ws.binance.com"));
        XMLConfig::parseAttribute(config, "APIKey", m_apiKey, std::string(""));
        XMLConfig::parseAttribute(config, "Secret", m_secret, std::string(""));
        // recvWindow used only for new orders (passed explicitly in new_order()).
        XMLConfig::parseAttribute(config, "NewOrderRecvWindowMs", newOrderRecvWindowMs, uint32_t(100));
        m_newOrderRecvWindowMs = newOrderRecvWindowMs;
        std::cout << "create api:" << m_host << m_port << m_apiKey << m_secret << std::endl;
        // In binapi::rest::fapi, the last ctor arg is used as a *default* recvWindow for all signed endpoints.
        // We want recvWindow to apply only to new orders (passed explicitly in new_order()), not cancels.
        m_api = std::make_unique<api_type>(m_ioctx, m_host, m_port, std::move(m_apiKey), std::move(m_secret), 0);
        std::cout << "end api" << std::endl;
        XMLConfig::parseAttribute(config, "InputOrdSig", inputOrdSigName, SigName("OrdSig"));
        XMLConfig::parseAttribute(config, "ExchOrdSig", exchOrdSigName, SigName("OrdUpdate"));

        subscribe<OrderUpdateSignal>(inputOrdSigName, MEMBER_SIGNAL_CB(onSignal));
        subscribe<OrderUpdateSignal>(exchOrdSigName, MEMBER_SIGNAL_CB(onUpdate));

    }
  //------------------------------------------------------------------------------------------------------------------//

  void OrderManager::startRx()
  {
    m_running = true;
    m_orderManagerThread = std::thread(&OrderManager::runOrderHandling, this);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void OrderManager::preStopRx() { m_running = false; }

  //------------------------------------------------------------------------------------------------------------------//

  void OrderManager::stopRx()
  {
    if (m_orderManagerThread.joinable())
      m_orderManagerThread.join();

    drainPendingOrders();
    cancelOpenOrdersOnShutdown();
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool OrderManager::onSignal(const SigName& sigName, SymbolVenueIndex symbolIndex, const SharedSig<OrderUpdateSignal>& sigPtr)
  {
    m_ringBuffer.emplace(sigName, symbolIndex, sigPtr);
    return true;
  }

  bool OrderManager::isTerminal(const OrderStatus & os)
  {
    return os == OrderStatus::Filled || os == OrderStatus::Canceled;
  }

  bool OrderManager::shouldForgetMissingOrder(int errorCode) const
  {
    return binapi::rest::e_error_equal(errorCode, binapi::rest::e_error::CANCEL_REJECTED)
        || binapi::rest::e_error_equal(errorCode, binapi::rest::e_error::NO_SUCH_ORDER);
  }

  void OrderManager::removeOrderFromLocalState(SymbolVenueIndex symbolVenueIndex, TradingOrder& order)
  {
    if (!order.orderId)
      return;

    auto& openPosSym = getOpenPos(symbolVenueIndex, order.side);
    openPosSym -= (order.quantity - order.cumQty);
    order = TradingOrder{};
  }

  bool OrderManager::onUpdate(const SigName& sigName, SymbolVenueIndex symbolIndex, const SharedSig<OrderUpdateSignal>& sigPtr)
  {
    const auto& to = sigPtr->order;
    auto& orderArray = m_orderMap[symbolIndex][util::toUnderlying(to.side)];

    double posChg = 0.0;

    auto& openPosSym = getOpenPos(symbolIndex, to.side);
    bool found = false;
    int firstEmpty = -1;

    for (int i = 0; i < 10 ; i++)
    {
      auto& op = orderArray[i];
      if (!op.orderId) 
      {
        firstEmpty = i;
      }
      if (op.orderId == to.orderId)
      {
        found = true;
        double origOpenPos = op.quantity - op.cumQty; // this is the original open quantity

        if (isTerminal(to.orderStatus))
        {
          posChg = -origOpenPos;
          op.orderId.clear();
        }
        else
        {
          double newPos = to.quantity - to.cumQty; // new open quantity
          posChg = newPos - origOpenPos;
          op = to;
        }

        // std::cout << "print all orders" <<std::endl;

        for (const auto& ord:orderArray)
        {
          if (ord.orderId)
          {
            std::cout << ord.orderId << "," << ord.orderStatus << std::endl;
          }
        }
        openPosSym += posChg;
        return true;
      }
    }

    if (!isTerminal(to.orderStatus))
    {
      if (firstEmpty >= 0)
      {
        orderArray[firstEmpty] = to;
        double newPos = to.quantity - to.cumQty; // new open quantity
        posChg = newPos;
        openPosSym += posChg;

        std::cout << "print all orders" <<std::endl;

        for (const auto& ord:orderArray)
        {
          if (ord.orderId)
          {
            std::cout << ord.orderId << "," << ord.orderStatus << std::endl;
          }
        }
      }
      else
      {
        std::cout << "Too Many Orders!" <<std::endl;
        return false;
      }
    }

    return true;
  }

  //------------------------------------------------------------------------------------------------------------------//

//   void OrderManager::onBadSignal(const SigName& sigName, SymbolVenueIndex symbolIndex, NanoTimestamp ts)
//   {

//     m_ringBuffer.emplace(sigName, symbolIndex, ts);
  
//   }

  //------------------------------------------------------------------------------------------------------------------//

  void OrderManager::runOrderHandling()
  {
    util::setThreadName("OrderHandling");

    RingBufPayload payload;

    while (m_running.load(std::memory_order_relaxed))
    {
      switch (m_ringBuffer.pop(payload))
      {
        case util::RBReadStatus::OK: orderHandling(payload.sigName, payload.symbolIndex, payload.data); break;

        case util::RBReadStatus::TOO_SLOW: LOG4CXX_WARN(m_logger, "Too slow writing to file... Losing data."); break;

        default: break;
      }
    }
  }

  void OrderManager::drainPendingOrders()
  {
    RingBufPayload payload;

    while (true)
    {
      switch (m_ringBuffer.pop(payload))
      {
        case util::RBReadStatus::OK:
          orderHandling(payload.sigName, payload.symbolIndex, payload.data);
          break;

        case util::RBReadStatus::TOO_SLOW:
          LOG4CXX_WARN(m_logger, "OrderManager shutdown drain lost buffered order updates.");
          break;

        default:
          return;
      }
    }
  }

  void OrderManager::cancelOpenOrdersOnShutdown()
  {
    if (!m_api)
      return;

    for (std::size_t symbolVenueIndex = 0; symbolVenueIndex < m_orderMap.size(); ++symbolVenueIndex)
    {
      auto& symbol = m_symbolTable.getSymbol(SymbolVenueIndex(symbolVenueIndex));

      for (std::size_t sideIndex = 0; sideIndex < m_orderMap[symbolVenueIndex].size(); ++sideIndex)
      {
        for (auto& order : m_orderMap[symbolVenueIndex][sideIndex])
        {
          if (!order.orderId || order.exchOid == 0)
            continue;

          auto result = m_api->cancel_order(symbol.str, order.exchOid, nullptr, nullptr);
          std::cout << "shutdown cancel " << order.orderId << "/" << order.exchOid << "/" << result.v << std::endl;
          std::cout << result.errmsg << std::endl;

          if (!result && shouldForgetMissingOrder(result.ec))
            removeOrderFromLocalState(SymbolVenueIndex(symbolVenueIndex), order);
        }
      }
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

    void OrderManager::orderHandling(
        const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SharedSig<OrderUpdateSignal>& data)
  {
    OrderStatus os = data->order.orderStatus;
    auto& symbol = m_symbolTable.getSymbol(symbolVenueIndex);
    binapi::e_side bside = static_cast<binapi::e_side>(data->order.side);
    if (os == OrderStatus::PendingNew)
    {
      const auto timestamp_ms = static_cast<std::size_t>(
          std::chrono::duration_cast<std::chrono::milliseconds>(data->order.exchTime.time_since_epoch()).count()
      );
      auto r = m_api->new_order(
             symbol.str
            ,bside
            ,binapi::e_type::limit
            ,binapi::e_time::GTC
            ,binapi::e_trade_resp_type::FULL
            ,std::to_string(data->order.quantity).c_str()
            ,std::to_string(data->order.price).c_str()
            ,(data->order.orderId)
            ,nullptr
            ,nullptr
        ,static_cast<std::size_t>(m_newOrderRecvWindowMs)
            ,timestamp_ms);
      std::cout << "new order " << data->order.orderId << "/" << r.v << std::endl;
      std::cout << r.errmsg << std::endl;
    }
    else
    {
      if (os == OrderStatus::PendingCancel)
      {
        // std::cout << "cancel all " << data->order.side << std::endl;
        if (!data->order.orderId)
        {// empty order ID, cancel all
          for (auto &c : m_orderMap[symbolVenueIndex][util::toUnderlying(data->order.side)])
          {
            if (c.orderId)
            {
              auto r = m_api->cancel_order(symbol.str, c.exchOid, nullptr, nullptr);
              std::cout << "cancel " << c.orderId <<"/"<< c.exchOid <<  "/" << r.v << std::endl;
              std::cout << r.errmsg << std::endl;

              if (!r && shouldForgetMissingOrder(r.ec))
                removeOrderFromLocalState(symbolVenueIndex, c);
            }
          }

        }
      }
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_NODE_TYPE({}, "OrderManager", [](Engine& engine, const tinyxml2::XMLElement& config) {
    return std::make_unique<OrderManager>(engine, config);
  });

}