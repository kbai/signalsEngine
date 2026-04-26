#pragma once

#include "CGEngine.hpp"

#include <Muse2/Common/Engine.hpp>
#include <Muse2/Common/Exception.hpp>

namespace muse2::cg
{
  //------------------------------------------------------------------------------------------------------------------//

  template <typename TSig>
  class Input;

  class CGNode
  {
  public:
    CGNode(const CGNode&) = delete;
    CGNode(CGNode&&) = delete;
    virtual ~CGNode() = default;

    CGNode& operator=(const CGNode&) = delete;
    CGNode& operator=(CGNode&&) = delete;

    const SigType& getOutSigType() const { return m_outSigType; }
    const SigSymIndex& getSigSymIndex() const { return m_sigSymIndex; }
    const SigName& getSigName() const { return m_sigSymIndex.sigName; }
    SymbolVenueIndex getSymbolVenueIndex() const { return m_sigSymIndex.symbolVenueIndex; }

    bool isExtInputNode() const { return m_isExtInputNode; }
    bool isSticky() const { return m_isSticky; }

    CGEngine& getCGEngine() const { return m_cgEngine; }
    Engine& getEngine() const;

    // Current state
    EvalSeq getLastEvalSeq() const { return m_lastEvalSeq; }

    bool isPublishingNode() const { return static_cast<bool>(m_outSigType); }

    bool isUpdated() const { return m_lastEvalSeq == m_cgEngine.getGroup(*this).getLastEvalSeq(); }

    bool hasValue() const { return m_lastEvalSeq != INVALID_EVAL_SEQ; }

    const SigHeader& getValue() const
    {
      assert(static_cast<bool>(m_outSigType) == true);
      return m_sig[0];
    }

    std::string getDescr() const { return m_cgEngine.getDescr(getSigSymIndex()); }

  protected:
    CGNode(CGEngine& cgEngine, const SigType& outSigType, const SigSymIndex& sigSymIndex, bool isSticky,
        bool isExtInputNode = false);

    explicit CGNode(CGEngine& cgEngine);

    SigHeader& getValueForWriting()
    {
      assert(static_cast<bool>(m_outSigType) == true);
      return m_sig[0];
    }

    void invalidate() { m_lastEvalSeq = INVALID_EVAL_SEQ; }

    void commit() { m_lastEvalSeq = m_cgEngine.getGroupAt(m_groupPosition).getLastEvalSeq(); }

    template <typename TSig>
    Input<TSig> getInput(
        const SigName& sigName, SymbolVenueIndex symbolVenueIndex, bool isWeak = false, bool isOptional = false);

    void setSticky(bool isSticky) { m_isSticky = isSticky; }

    virtual void onInputsSetup() = 0;
    virtual void onValueInit() {}
    virtual void onUpdate() = 0;

    virtual void startRx() {}
    virtual void startTx() {}
    virtual void preStopRx() {}
    virtual void preStopTx() {}
    virtual void stopRx() {}
    virtual void stopTx() {}

    bool isExtInputValueSet() const { return static_cast<bool>(getExtInputValue()); }
    SigPtr& getExtInputValue() { return m_extInputSigPtr; }
    const SigPtr& getExtInputValue() const { return m_extInputSigPtr; }

  private:
    //----------------------------------------------------------------------------------------------------------------//

    CGEngine& m_cgEngine;

    bool m_isSticky;
    const bool m_isExtInputNode = false;

    const SigType m_outSigType;
    const SigSymIndex m_sigSymIndex;

    NodePosition m_nodePosition = NodePosition::UNDEFINED;
    GroupPosition m_groupPosition = GroupPosition::UNDEFINED;

    std::vector<NodePosition> m_selNodeCache;

    std::unique_ptr<Edges> m_edgesPtr; // transient

    std::vector<NodePosition> m_dependentPositions;
    EvalSeq m_selectedEvalSeq = INVALID_EVAL_SEQ;

    SigPtr m_extInputSigPtr;
    SigAllocator* m_sigAllocatorPtr = nullptr;
    PubHandle<SigHeader> m_pubHandle;

    EvalSeq m_lastEvalSeq = INVALID_EVAL_SEQ;

    //----------------------------------------------------------------------------------------------------------------//
    // m_sig must be the last member in the class.
    //------------------------------------------//
    // m_sig must be the last member in the class.
    //----------------------------------------------------------------------------------------------------------------//

    alignas(std::max_align_t) SigHeader m_sig[0]; // must be last!

    //----------------------------------------------------------------------------------------------------------------//
    // Used by CGEngine:
    //----------------------------------------------------------------------------------------------------------------//
    friend CGEngine;

    EvalSeq getSelectedEvalSeq() const { return m_selectedEvalSeq; }
    void setSelectedEvalSeq(EvalSeq evalSeq) { m_selectedEvalSeq = evalSeq; }

    void setNodePosition(NodePosition pos) { m_nodePosition = pos; }
    NodePosition getNodePosition() const { return m_nodePosition; }
    void setGroupPosition(GroupPosition pos) { m_groupPosition = pos; }
    GroupPosition getGroupPosition() const { return m_groupPosition; }

    const std::vector<NodePosition>& getDependentPositions() const { return m_dependentPositions; }
    void setDependentPositions(std::vector<NodePosition>&& arr) { m_dependentPositions = std::move(arr); }

    void setupInputs() { onInputsSetup(); }
    void initValue() { onValueInit(); }
    void evaluate() { onUpdate(); }

    std::unique_ptr<Edges>& getEdges() { return m_edgesPtr; }
    const std::unique_ptr<Edges>& getEdges() const { return m_edgesPtr; }

    bool isExtOutput() const { return static_cast<bool>(m_pubHandle); }
    void setupExtPublishing(PubHandle<SigHeader> pubHandle, SigAllocator& sigAllocator);

    void publishExtOutputSignal();

    //----------------------------------------------------------------------------------------------------------------//
  };

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const CGNode& node);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::cg