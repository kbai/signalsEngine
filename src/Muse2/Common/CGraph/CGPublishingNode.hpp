#pragma once

#include "CGNodeWithValue.hpp" // NOLINT(llvm-include-order)
#include "CGNodeImpl.hpp"

#include <Muse2/Common/Engine.hpp>

#include <Muse2/StdSig/FloatSignal.hpp>

namespace muse2::cg
{
  //------------------------------------------------------------------------------------------------------------------//

  template <typename TSig>
  class CGPublishingNode : public CGNodeWithValue<TSig>
  {
    static_assert(IsSignal_v<TSig>);

  protected:
    CGPublishingNode(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex,
        bool isSticky = false, bool isExtInputNode = false)
      : CGNodeWithValue<TSig>(cgEngine, {outSigName, outSymbolVenueIndex}, isSticky, isExtInputNode)
    {}

    CGPublishingNode(CGEngine& cgEngine, const SigName& outSigName, const Symbol& outSymbol, const Venue& outVenue,
        bool isSticky = false, bool isExtInputNode = false)
      : CGNodeWithValue<TSig>(cgEngine,
          {outSigName, this->getEngine().getSymbolTable().getSymbolVenueIndex(outSymbol, outVenue)}, isSticky,
          isExtInputNode)
    {}
  };

  template <>
  class CGPublishingNode<comp::FloatSignal> : public CGNodeWithValue<comp::FloatSignal>
  {
  protected:
    CGPublishingNode(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex,
        bool isSticky = false, bool isExtInputNode = false)
      : CGNodeWithValue<comp::FloatSignal>(cgEngine, {outSigName, outSymbolVenueIndex}, isSticky, isExtInputNode)
    {
      new (&getValueForWriting()) comp::FloatSignal({}, std::numeric_limits<double>::quiet_NaN());
    }

    CGPublishingNode(CGEngine& cgEngine, const SigName& outSigName, const Symbol& outSymbol, const Venue& outVenue,
        bool isSticky = false, bool isExtInputNode = false)
      : CGPublishingNode(cgEngine, outSigName, getEngine().getSymbolTable().getSymbolVenueIndex(outSymbol, outVenue),
          isSticky, isExtInputNode)
    {}

    void publish(NanoTimestamp time, double value)
    {
      auto& sig = getValueForWriting();
      sig.h.time = time;
      sig.value = value;

      commit();
    }
  };

  //------------------------------------------------------------------------------------------------------------------//
  template <typename TThrottler>
  class ThrottledPublishingNode : public CGPublishingNode<comp::FloatSignal>
  {
  protected:
    ThrottledPublishingNode(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex,
        TThrottler&& throttler = {}, bool isSticky = false, bool isExtInputNode = false)
      : CGPublishingNode<comp::FloatSignal>(cgEngine, outSigName, outSymbolVenueIndex, isSticky, isExtInputNode),
        m_throttler(std::move(throttler))
    {}

    void publish(NanoTimestamp time, double value)
    {
      if (m_throttler(time, value))
      {
        auto& sig = getValueForWriting();
        sig.h.time = time;
        sig.value = value;

        commit();
      }
    }

  private:
    TThrottler m_throttler;
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::cg