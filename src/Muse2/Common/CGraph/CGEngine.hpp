#pragma once

#include "CGListener.hpp"
#include "Types.hpp"

#include <Muse2/Common/Engine.hpp>

#include <log4cxx/logger.h>

#include <map>
#include <unordered_map>
#include <vector>

//#define MUSE2_CGENGINE_LATENCY_STAT

namespace muse2::cg
{
  //------------------------------------------------------------------------------------------------------------------//

  class CGEngine
  {
  public:
    struct Group : public util::SpinMutex
    {
      explicit Group(const CGEngine& parent) : parent(parent) {}

      const CGEngine& parent;

      GroupPosition groupId = GroupPosition::UNDEFINED;
      EvalSeq lastEvalSeq = 0;
      std::vector<NodePosition> selectedNodes;
      std::vector<CGNode*> extOutputNodes;
      std::vector<NodePosition> nodes;

#ifdef MUSE2_CGENGINE_LATENCY_STAT
      static constexpr std::size_t LATENCY_BUCKET_COUNT = 10;
      static constexpr std::size_t EVAL_SIZE_PER_LATENCY_BUCKET = 100;
      std::array<std::tuple<uint64_t, uint64_t>, LATENCY_BUCKET_COUNT> latencyBuckets;
#endif // MUSE2_CGENGINE_LATENCY_STAT

      void selectDependentsForEval(NodePosition nodePosition);
      void selectNodesForEval();
      void evaluateNode(CGNode& node);
      void doEvaluate();
      void evaluateAll();
      EvalSeq getLastEvalSeq() const { return lastEvalSeq; }
      std::vector<NodePosition> preSelectNodes(NodePosition start);
      void logLatencies() const;
    };

    CGEngine(Engine& engine, const tinyxml2::XMLElement& config, std::string name = std::string(),
        const Node* requestor = nullptr);
    explicit CGEngine(Engine& engine, std::string name, bool rmUnusedNodes = false, bool cache = true);

    CGEngine(const CGEngine&) = delete;
    CGEngine(CGEngine&&) = delete;

    ~CGEngine();

    CGEngine& operator=(const CGEngine&) = delete;
    CGEngine& operator=(CGEngine&&) = delete;

    const std::string& getName() const;

    bool addExtInputSignal(const SigName& name);
    bool addExtOutputSignal(const SigName& name);
    void addExtTriggerSignal(const SigName& name);

    const std::set<SigName>& getExtInputSignals() const;
    const std::set<SigName>& getExtOutputSignals() const;

    void addNode(std::unique_ptr<CGNode>&& nodePtr);
    void addListener(std::unique_ptr<CGListener>&& listenerPtr);

    bool isExternallyTriggered() const;

    void initializeGraph(bool doStart = true);

    void startRx();
    void startTx();
    void preStopRx();
    void preStopTx();
    void stopRx();
    void stopTx();

    Engine& getEngine() const { return m_engine; }

    void evaluate(const std::vector<const CGNode*>& seedNodes);
    void evaluateAll();

    void logLatencies() const;

    std::string getDescr(const SigSymIndex& sigSymIndex);

    std::size_t getGroupsCount() const { return m_groups.size(); }
    const Group& getGroupAt(GroupPosition position) const { return *m_groups[position]; };

  private:
    enum class Phase
    {
      CONFIG,             // Setup whole graph parameters
      INIT,               // Fill graph with nodes
      INPUTS_SETUP,       // Node's input construction
      GRAPH_CONSTRUCTION, // Graph construction started
      GRAPH_CONSTRUCTED,  // Graph is ready
      RX_STARTED,         // Node receivers initialization is finished
      RUNNING,            // Graph is ready to serve signals
      TX_PRE_STOPPED,     // All cgnodes received command to prepare to stop transmitting data
      TX_STOPPED,         // All cgnodes received command to stop transmitting data
      RX_PRE_STOPPED,     // All cgnodes received command to prepare to stop receiving data
      RX_STOPPED          // Graph is shut down
    };

    static constexpr uint32_t LOG_MODE_NODE_ADDITION = 1U << 0U;
    static constexpr uint32_t LOG_MODE_GROUP_CONTENTS = 1U << 1U;

    std::string m_name;
    const Node* m_requestor = nullptr;
    uint32_t m_logMode = 0;
    log4cxx::LoggerPtr m_logger = log4cxx::Logger::getLogger("CG");
    Phase m_phase = Phase::CONFIG;
    Engine& m_engine;

    bool m_rmUnusedNodes = true;
    bool m_cache = true;
    bool m_triggerEvaluationOnEachExternalInput = true;
    bool m_parallelGroupExecution = true;

    std::set<SigName> m_extInputSignals;
    std::set<SigName> m_extOutputSignals;
    std::vector<SigName> m_triggerSignals;

    Group& getGroup(NodePosition position);
    Group& getGroup(const CGNode& node);

    std::unordered_map<SigName, SigType> m_sigTypes;
    std::vector<std::unique_ptr<CGNode>> m_nodes;
    std::unordered_map<SigSymIndex, CGNode*> m_publishingNodeMap; // transient - needed only through GraphSetupPhase.
    std::map<SigName, std::unique_ptr<std::vector<NodePosition>>> m_extInputNodeMap;
    std::vector<std::unique_ptr<Group>> m_groups;

    //NanoTimestamp m_lastEvalTime;

    std::vector<std::unique_ptr<CGListener>> m_listeners;

    void evaluate();
    void createObjectsFromConfig(const tinyxml2::XMLElement& config);
    void createNodesFromConfig(const tinyxml2::XMLElement& config);
    void createListenersFromConfig(const tinyxml2::XMLElement& config);
    //void setupExtPublishing();
    bool isExtInputSignalConfigured(const SigName& sigName);
    void parseGeneralConfig(const tinyxml2::XMLElement& config);
    void doAddNode(std::unique_ptr<CGNode>&& nodePtr);
    void removeUnusedNodes();
    void buildDependentNodeLists();
    void buildDependentNodePositionLists();
    void sortNodes();
    void fillGroups();
    void initNodesValues();
    void buildExtInputNodeMap();
    void onExtInputSignal(
        std::vector<NodePosition>& extInputNodes, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr);
    void onExtTrigger();
    void subscribeToExtInputs();
    void subscribeToTriggers();
    void subscribeToExtInputSignals();
    void initListeners();
    const CGNode* getInputNode(CGNode& askingNode, const SigType& sigType, const SigSymIndex& sigSymIndex, bool weak,
        const std::function<std::unique_ptr<CGNode>(CGEngine&, const SigSymIndex&)>* extNodeCreatorPtr = nullptr);
    void preSelectNodes();
    void resetAllSelectedEvalSeq();
    void start();
    void stop();
    static void updateGroupPosition(CGNode& node, GroupPosition targetGroup);

    friend class CGNode;
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::cg