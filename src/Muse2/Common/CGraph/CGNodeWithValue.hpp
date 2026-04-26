
#pragma once
#include "CGNode.hpp"

namespace muse2::cg
{
  //------------------------------------------------------------------------------------------------------------------//

  template <typename TSig>
  class CGNodeWithValue : public CGNode
  {
    static_assert(IsSignal_v<TSig>, "TSig must be a signal type.");
    static_assert(TSig::DIMS == 0, "Only zero-dimensional signals are supported in CG.");

  public:
    using Signal = TSig;

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    const TSig& getValue() const { return reinterpret_cast<const TSig&>(CGNode::getValue()); }

  protected:
    CGNodeWithValue(
        CGEngine& cgEngine, const SigSymIndex& outputSigSymIndex, bool isSticky, bool isExtInputNode = false)
      : CGNode(cgEngine, TSig::TYPE, outputSigSymIndex, isSticky, isExtInputNode)
    {
      new (&CGNode::getValueForWriting()) SigHeader(TSig::TYPE_ID, {}, sizeof(TSig));
    }

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    TSig& getValueForWriting() { return reinterpret_cast<TSig&>(CGNode::getValueForWriting()); }

  private:
    std::byte _m_sigBuf[sizeof(TSig)]; // NOLINT(readability-identifier-naming)
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::cg
