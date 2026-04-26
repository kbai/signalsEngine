#pragma once

#include <Muse2/Common/NodeBase.hpp>
#include <Muse2/StdSig/BookImbalanceSignal.hpp>
#include <Muse2/StdSig/BookImbalanceDiffSignal.hpp>

#include <vector>

namespace muse2::comp
{
  class BookImbalanceDiff final : public NodeBase
  {
  public:
    BookImbalanceDiff(Engine& engine, const tinyxml2::XMLElement& config);

  private:
    bool onA(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SharedSig<BookImbalanceSignal>& sigPtr);
    bool onB(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SharedSig<BookImbalanceSignal>& sigPtr);

    void maybePublish(SymbolVenueIndex symbolVenueIndex, NanoTimestamp triggerTime);

    SigName m_inputA;
    SigName m_inputB;
    PubHandle<BookImbalanceDiffSignal> m_outPub;

    struct Last
    {
      NanoTimestamp time{};
      double bid{};
      double ask{};
      double imb{};
      bool valid{false};
    };

    std::vector<Last> m_lastA;
    std::vector<Last> m_lastB;
  };

} // namespace muse2::comp
