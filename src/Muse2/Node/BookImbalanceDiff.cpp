#include "BookImbalanceDiff.hpp"

#include <Muse2/Common/Registry.hpp>

#include <algorithm>

namespace muse2::comp
{
  BookImbalanceDiff::BookImbalanceDiff(Engine& engine, const tinyxml2::XMLElement& config) : NodeBase(engine, config)
  {
    SigName outSig;
    XMLConfig::parseAttribute(config, "InputA", m_inputA, SigName("BookImbalanceInc"));
    XMLConfig::parseAttribute(config, "InputB", m_inputB, SigName("BookImbalanceCg"));
    XMLConfig::parseAttribute(config, "Output", outSig, SigName("BookImbalanceDiff"));

    m_outPub = registerSignal<BookImbalanceDiffSignal>(outSig);

    subscribe<BookImbalanceSignal>(m_inputA, MEMBER_SIGNAL_CB(onA));
    subscribe<BookImbalanceSignal>(m_inputB, MEMBER_SIGNAL_CB(onB));

    const auto cap = m_symbolTable.getSymbolVenueCapacity();
    m_lastA.assign(cap, Last{});
    m_lastB.assign(cap, Last{});
  }

  bool BookImbalanceDiff::onA(const SigName&, SymbolVenueIndex symbolVenueIndex, const SharedSig<BookImbalanceSignal>& sigPtr)
  {
    const auto* s = sigPtr.get();
    auto& last = m_lastA[symbolVenueIndex];
    last.time = s->h.time;
    last.bid = s->bidWeightedSize;
    last.ask = s->askWeightedSize;
    last.imb = s->imbalance;
    last.valid = true;

    maybePublish(symbolVenueIndex, s->h.time);
    return true;
  }

  bool BookImbalanceDiff::onB(const SigName&, SymbolVenueIndex symbolVenueIndex, const SharedSig<BookImbalanceSignal>& sigPtr)
  {
    const auto* s = sigPtr.get();
    auto& last = m_lastB[symbolVenueIndex];
    last.time = s->h.time;
    last.bid = s->bidWeightedSize;
    last.ask = s->askWeightedSize;
    last.imb = s->imbalance;
    last.valid = true;

    maybePublish(symbolVenueIndex, s->h.time);
    return true;
  }

  void BookImbalanceDiff::maybePublish(SymbolVenueIndex symbolVenueIndex, NanoTimestamp triggerTime)
  {
    const auto& a = m_lastA[symbolVenueIndex];
    const auto& b = m_lastB[symbolVenueIndex];
    if(!(a.valid && b.valid))
    {
      return;
    }

    const auto outTime = std::max(a.time, b.time);
    const auto ts = (triggerTime > outTime) ? triggerTime : outTime;

    const double bidDiff = a.bid - b.bid;
    const double askDiff = a.ask - b.ask;
    const double imbDiff = a.imb - b.imb;

    const auto& outSig = m_alloc.makeShared<BookImbalanceDiffSignal>(ts, bidDiff, askDiff, imbDiff);
    m_outPub.publish(symbolVenueIndex, outSig);
  }

  REGISTER_NODE_TYPE({}, "BookImbalanceDiff", [](Engine& engine, const tinyxml2::XMLElement& config) {
    return std::make_unique<BookImbalanceDiff>(engine, config);
  });

} // namespace muse2::comp
