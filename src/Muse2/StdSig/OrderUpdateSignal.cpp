#include "OrderUpdateSignal.hpp"

#include <Muse2/Common/MarketDataIO.hpp>
#include <Muse2/Common/KdbTraits.hpp>

#include <Muse2/Common/Registry.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_SIGNAL_TYPE(OrderUpdateSignal);

  //------------------------------------------------------------------------------------------------------------------//

  void OrderUpdateSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const OrderUpdateSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    os <<s.order.orderId <<','<< s.order.exchOid <<','<< s.order.exchTime << ',' << s.order.price << ',' << s.order.quantity << ',' << s.order.side 
      << "," << s.order.orderStatus <<"," << s.order.lastPx << "," << s.order.lastQty << "," << s.order.cumQty;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void OrderUpdateSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const OrderUpdateSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)

    os << "csv print not yet implemented";

    os << s.order.exchTime << ',' << s.order.price << ',' << s.order.quantity << ',' << s.order.side << ',' << s.order.orderStatus;
      //  << ','
      //  << s.trade.side << ',' << s.trade.qual[0] << ',' << s.trade.qual[1] << ',' << s.trade.qual[2] << ','
      //  << s.trade.qual[3];
  }


  namespace
  {
    const char* sideToSym(muse2::Side side)
    {
      switch (side)
      {
        case muse2::Side::BUY: return "BUY";
        case muse2::Side::SELL: return "SELL";
        case muse2::Side::SHORT_SELL: return "SHORT_SELL";
        case muse2::Side::UNKNOWN: return "UNKNOWN";
      }
      return "UNKNOWN";
    }

    const char* orderStatusToSym(muse2::OrderStatus st)
    {
      // OrderStatus is a bitmask; choose the most informative single label.
      using OS = muse2::OrderStatus;
      if (st == OS::Unknown) return "Unknown";
      if (st == OS::PendingNew) return "PendingNew";
      if ((static_cast<uint8_t>(st) & static_cast<uint8_t>(OS::New)) != 0) return "New";
      if ((static_cast<uint8_t>(st) & static_cast<uint8_t>(OS::PartialFilled)) != 0) return "PartialFilled";
      if ((static_cast<uint8_t>(st) & static_cast<uint8_t>(OS::PendingCancel)) != 0) return "PendingCancel";
      if ((static_cast<uint8_t>(st) & static_cast<uint8_t>(OS::Canceled)) != 0) return "Canceled";
      if ((static_cast<uint8_t>(st) & static_cast<uint8_t>(OS::Filled)) != 0) return "Filled";
      if ((static_cast<uint8_t>(st) & static_cast<uint8_t>(OS::Expired)) != 0) return "Expired";
      if ((static_cast<uint8_t>(st) & static_cast<uint8_t>(OS::Rejected)) != 0) return "Rejected";
      return "Unknown";
    }

    void defineKdbSchema(kdbtraits::SchemaBuilder& builder)
    {
      builder
          .addTimestamp("exchangeTime", true)
          .addSymbol("orderId")
          .addLong("exchOid")
          .addSymbol("side")
          .addSymbol("orderStatus")
          .addFloat("price")
          .addFloat("quantity")
          .addFloat("lastPx")
          .addFloat("lastQty")
          .addFloat("cumQty")
          .addLong("isFuture");
    }
    bool writeSignal(kdbtraits::Buffer& buffer, const SigHeader& sig)
    {
      const auto& signal = reinterpret_cast<const OrderUpdateSignal&>(sig);
      buffer
          .addTimestamp(signal.order.exchTime)
          .addSymbol(signal.order.orderId)
          .addLong(static_cast<int64_t>(signal.order.exchOid))
          .addSymbol(sideToSym(signal.order.side))
          .addSymbol(orderStatusToSym(signal.order.orderStatus))
          .addFloat(signal.order.price)
          .addFloat(signal.order.quantity)
          .addFloat(signal.order.lastPx)
          .addFloat(signal.order.lastQty)
          .addFloat(signal.order.cumQty)
          .addLong(static_cast<int64_t>(signal.order.isFuture));
      return true;
    }
    REGISTER_KDB_TRAITS(OrderUpdateSignal, defineKdbSchema, writeSignal);

  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp

