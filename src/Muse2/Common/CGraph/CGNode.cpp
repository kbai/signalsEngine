#include "CGNode.hpp"
#include "CGEngine.hpp"

namespace muse2::cg
{
  //------------------------------------------------------------------------------------------------------------------//

  CGNode::CGNode(
      CGEngine& cgEngine, const SigType& outSigType, const SigSymIndex& sigSymIndex, bool isSticky, bool isExtInputNode)
    : m_cgEngine(cgEngine),
      m_isSticky(isSticky),
      m_isExtInputNode(isExtInputNode),
      m_outSigType(outSigType),
      m_sigSymIndex(sigSymIndex)
  {
#ifdef __GNUC__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Winvalid-offsetof"
#endif // __GNUC__
    static_assert(sizeof(CGNode) == offsetof(CGNode, m_sig), "m_sig must be the last member in the class!");
#ifdef __GNUC__
#pragma GCC diagnostic pop
#endif // __GNUC__

    //assert(outSigType);
    assert(sigSymIndex.sigName);
    assert(sigSymIndex.symbolVenueIndex.ok());
  }

  //------------------------------------------------------------------------------------------------------------------//

  CGNode::CGNode(CGEngine& cgEngine) : m_cgEngine(cgEngine), m_isSticky(true) {}

  //------------------------------------------------------------------------------------------------------------------//

  Engine& CGNode::getEngine() const { return m_cgEngine.getEngine(); }

  //------------------------------------------------------------------------------------------------------------------//

  void CGNode::publishExtOutputSignal()
  {
    auto& sig = getValue();

    auto sigPtr = m_sigAllocatorPtr->allocate<SigHeader>(sig.sigSize);

    std::memcpy(sigPtr.get(), &sig, sig.sigSize);

    m_pubHandle.publish(m_sigSymIndex.symbolVenueIndex, sigPtr);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGNode::setupExtPublishing(PubHandle<SigHeader> pubHandle, SigAllocator& sigAllocator)
  {
    m_sigAllocatorPtr = &sigAllocator;
    m_pubHandle = pubHandle;
    m_isSticky = true;
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::cg
