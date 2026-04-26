#include "CGEngine.hpp"
#include "CGNode.hpp"

#include <Muse2/Common/XMLConfig.hpp>

#include <Muse2/Util/String.hpp>

#include <mutex>

namespace muse2::cg
{

  //------------------------------------------ CGEngine::Group -------------------------------------------------------//

  void CGEngine::Group::selectDependentsForEval(NodePosition nodePosition)
  {
    const auto& node = *parent.m_nodes[nodePosition];

    for (auto dependentPosition : node.getDependentPositions())
    {
      auto& dependentNode = *parent.m_nodes[dependentPosition];

      if (dependentNode.getSelectedEvalSeq() != lastEvalSeq)
      {
        dependentNode.setSelectedEvalSeq(lastEvalSeq);
        selectedNodes.emplace_back(dependentPosition);
        selectDependentsForEval(dependentPosition);
      }
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::Group::selectNodesForEval()
  {
    auto initSelectionSize = selectedNodes.size();
    for (decltype(initSelectionSize) i = 0; i < initSelectionSize; ++i)
    {
      auto pos = selectedNodes[i];
      parent.m_nodes[pos]->setSelectedEvalSeq(lastEvalSeq);
      selectDependentsForEval(pos);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  inline void CGEngine::Group::evaluateNode(CGNode& node)
  {
    try
    {
      node.evaluate();

      if (node.isExtOutput() && node.isUpdated())
        extOutputNodes.push_back(&node);
    }
    catch (const std::exception& ex)
    {
      LOG4CXX_ERROR(parent.m_logger, STACK_MSG("Node " << node.getDescr() << " failed to evaluate", ex.what()));
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  // Pre-condition: m_extInputMutex is locked
  void CGEngine::Group::doEvaluate()
  {
#ifdef MUSE2_CGENGINE_LATENCY_STAT
    auto ts0 = Clock::nonBulletNow();
#endif // MUSE2_CGENGINE_LATENCY_STAT

    ++lastEvalSeq;

    std::vector<NodePosition>* selectedNodesPtr;

    if (parent.m_cache && selectedNodes.size() == 1)
    {
      selectedNodesPtr = &parent.m_nodes[selectedNodes.front()]->m_selNodeCache;
    }
    else
    {
      selectNodesForEval();
      std::sort(selectedNodes.begin(), selectedNodes.end());
      selectedNodesPtr = &selectedNodes;
    }

    for (auto nodePosition : *selectedNodesPtr)
      evaluateNode(*parent.m_nodes[nodePosition]);

#ifdef MUSE2_CGENGINE_LATENCY_STAT
    auto ts1 = Clock::nonBulletNow();
#endif // MUSE2_CGENGINE_LATENCY_STAT

    for (auto& listener : parent.m_listeners)
      listener->onChange(groupId, *selectedNodesPtr);

    for (auto nodePtr : extOutputNodes)
      nodePtr->publishExtOutputSignal();

#ifdef MUSE2_CGENGINE_LATENCY_STAT
    auto bucketIndex = selectedNodesPtr->size() / EVAL_SIZE_PER_LATENCY_BUCKET;
    bucketIndex = std::min(bucketIndex, LATENCY_BUCKET_COUNT - 1);
    auto& bucket = latencyBuckets[bucketIndex];
    std::get<0>(bucket) += (ts1 - ts0).count();
    ++std::get<1>(bucket);

    if (std::get<1>(bucket) % 10000 == 0)
    {
      auto bucketRangeStart = bucketIndex * EVAL_SIZE_PER_LATENCY_BUCKET;
      LOG4CXX_INFO(parent.m_logger,
          "Latency group " << groupId << " [" << bucketRangeStart << '-'
                           << (bucketRangeStart + EVAL_SIZE_PER_LATENCY_BUCKET - 1) << "]: " << std::get<1>(bucket)
                           << " samples, " << (std::get<0>(bucket) / std::get<1>(bucket)) << "ns");
    }
#endif // MUSE2_CGENGINE_LATENCY_STAT

    extOutputNodes.clear();
    selectedNodes.clear();
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::Group::evaluateAll()
  {
    assert(parent.m_phase == Phase::GRAPH_CONSTRUCTED || parent.m_phase == Phase::RUNNING);

    ++lastEvalSeq;

    for (auto nodePos : nodes)
      evaluateNode(*parent.m_nodes[nodePos]);

    for (auto& listener : parent.m_listeners)
      listener->onChange(groupId, nodes);

    for (auto nodePtr : extOutputNodes)
      nodePtr->publishExtOutputSignal();

    extOutputNodes.clear();
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::vector<NodePosition> CGEngine::Group::preSelectNodes(NodePosition start)
  {
    selectedNodes.clear();
    selectedNodes.push_back(start);
    selectNodesForEval();
    std::sort(selectedNodes.begin(), selectedNodes.end());

    // Reset selected marks
    for (auto pos : selectedNodes)
    {
      parent.m_nodes[pos]->setSelectedEvalSeq(INVALID_EVAL_SEQ);
    }
    std::vector<NodePosition> ret(std::move(selectedNodes));
    selectedNodes.clear();
    return ret;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::Group::logLatencies() const
  {
#ifdef MUSE2_CGENGINE_LATENCY_STAT
    std::size_t bucketIndex = 0;

    for (auto& bucket : latencyBuckets)
    {
      if (std::get<1>(bucket) != 0)
      {
        auto bucketRangeStart = bucketIndex * EVAL_SIZE_PER_LATENCY_BUCKET;
        LOG4CXX_INFO(parent.m_logger,
            "Latency group " << groupId << " [" << bucketRangeStart << '-'
                             << (bucketRangeStart + EVAL_SIZE_PER_LATENCY_BUCKET - 1) << "]: " << std::get<1>(bucket)
                             << " samples, " << (std::get<0>(bucket) / std::get<1>(bucket)) << "us");
      }

      ++bucketIndex;
    }
#endif // MUSE2_CGENGINE_LATENCY_STAT
  }

  //------------------------------------------------ CGEngine --------------------------------------------------------//

  CGEngine::CGEngine(Engine& engine, const tinyxml2::XMLElement& config, std::string name, const Node* requestor)
    : m_name(std::move(name)),
      m_requestor(requestor),
      m_logger(log4cxx::Logger::getLogger("CG-" + m_name)),
      m_engine(engine)
  {
    parseGeneralConfig(config);
    m_phase = Phase::INIT;
    createObjectsFromConfig(config);
    m_triggerEvaluationOnEachExternalInput = m_triggerSignals.empty();
  }

  //------------------------------------------------------------------------------------------------------------------//

  CGEngine::CGEngine(Engine& engine, std::string name, bool rmUnusedNodes, bool cache)
    : m_name(std::move(name)),
      m_logger(log4cxx::Logger::getLogger("CG-" + m_name)),
      m_engine(engine),
      m_rmUnusedNodes(rmUnusedNodes),
      m_cache(cache)
  {}

  //------------------------------------------------------------------------------------------------------------------//

  CGEngine::~CGEngine()
  {
    if (m_phase == Phase::RUNNING)
      stop();
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::initializeGraph(bool doStart)
  {
    try
    {
      assert(m_phase == Phase::CONFIG || m_phase == Phase::INIT);

      m_phase = Phase::INPUTS_SETUP;

      // We may add more nodes inside the loop, we cannot use std::for_each().
      const auto nodeCount = m_nodes.size();
      for (std::size_t i = 0; i < nodeCount; ++i)
        m_nodes[i]->setupInputs();

      LOG4CXX_INFO(m_logger, "Added " << m_nodes.size() << " nodes.");

      m_phase = Phase::GRAPH_CONSTRUCTION;

      m_publishingNodeMap.clear();

      // Verify number of nodes
      auto maxNodeCount = std::size_t(std::numeric_limits<NodePosition>::max()) + 1;
      if (m_nodes.size() > maxNodeCount)
      {
        THROW_CONFIG_EX("Maximum number of nodes exceeded (number of nodes added: "
            << m_nodes.size() << ", max nodes allowed: " << maxNodeCount << ").");
      }

      // Uses InputNodes vector and dependentNodeCount
      if (m_rmUnusedNodes)
      {
        removeUnusedNodes();
        LOG4CXX_INFO(m_logger, m_nodes.size() << " nodes left after unused node elimination.");
      }

      /*{
      std::stringstream ss;
      std::for_each(m_nodes.begin(), m_nodes.end(), [&ss](auto& nodePtr) { ss << "\n  " << nodePtr->getDescr(); });
      LOG4CXX_INFO(m_logger, "Nodes:" << ss.str());
    }*/

      // Builds DependentNodes and inputNodeCount
      buildDependentNodeLists();

      // Uses DependentNodes and inputNodeCount
      sortNodes();

      fillGroups();

      LOG4CXX_INFO(m_logger, "Contains " << m_groups.size() << " independent group(s)");
      if (m_logMode & LOG_MODE_GROUP_CONTENTS)
      {
        for (const auto& group : m_groups)
        {
          LOG4CXX_INFO(m_logger,
              "  group " << group->groupId << " (size " << group->nodes.size()
                         << "): " << util::inLine(group->nodes, ", ", [this](auto& out, const auto nodePosition) {
                              out << m_nodes[nodePosition]->getDescr();
                            }));
        }
      }

      initNodesValues();

      buildDependentNodePositionLists();

      // At this point CGNode's transient member are not needed any more
      std::for_each(m_nodes.begin(), m_nodes.end(), [](auto& nodePtr) { nodePtr->getEdges().reset(); });

      buildExtInputNodeMap();

      subscribeToExtInputs();

      initListeners();

      if (m_cache)
        preSelectNodes();

      m_phase = Phase::GRAPH_CONSTRUCTED;

      if (doStart)
        start();
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX(ex, "Error initialisation of graph '" << m_name << '\'');
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::createObjectsFromConfig(const tinyxml2::XMLElement& config)
  {
    constexpr auto ELEM_NODES = "Nodes";
    constexpr auto ELEM_LISTENERS = "Listeners";

    auto nodesElemPtr = config.FirstChildElement(ELEM_NODES);
    XMLConfig::markProcessed(nodesElemPtr);
    if (nodesElemPtr)
      createNodesFromConfig(*nodesElemPtr);

    auto listenersElemPtr = config.FirstChildElement(ELEM_LISTENERS);
    XMLConfig::markProcessed(listenersElemPtr);
    if (listenersElemPtr)
      createListenersFromConfig(*listenersElemPtr);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::createNodesFromConfig(const tinyxml2::XMLElement& config)
  {
    for (auto nodeElemPtr = config.FirstChildElement(); nodeElemPtr; nodeElemPtr = nodeElemPtr->NextSiblingElement())
    {
      XMLConfig::markProcessed(nodeElemPtr);

      auto type = nodeElemPtr->Name();

      if (type[0] == '_')
        continue;

      LOG4CXX_INFO(m_logger, "Invoking CG Node builder '" << type << "'...");

      auto nodes = getRegistry().createCGNodes(type, *this, *nodeElemPtr);

      for (auto& nodePtr : nodes)
        doAddNode(std::move(nodePtr));
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::createListenersFromConfig(const tinyxml2::XMLElement& config)
  {
    for (auto listenerElemPtr = config.FirstChildElement(); listenerElemPtr;
         listenerElemPtr = listenerElemPtr->NextSiblingElement())
    {
      XMLConfig::markProcessed(listenerElemPtr);

      auto type = listenerElemPtr->Name();

      if (type[0] == '_')
        continue;

      LOG4CXX_INFO(m_logger, "Invoking CG Listener builder '" << type << "'...");

      auto listenerPtr = getRegistry().createCGListener(type, *this, *listenerElemPtr);

      addListener(std::move(listenerPtr));
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  const std::string& CGEngine::getName() const { return m_name; }

  //------------------------------------------------------------------------------------------------------------------//

  bool CGEngine::addExtInputSignal(const SigName& name)
  {
    assert(m_phase == Phase::CONFIG);
    return m_extInputSignals.insert(name).second;
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool CGEngine::addExtOutputSignal(const SigName& name)
  {
    assert(m_phase == Phase::CONFIG);
    return m_extOutputSignals.insert(name).second;
  }

  //------------------------------------------------------------------------------------------------------------------//

  const std::set<SigName>& CGEngine::getExtInputSignals() const { return m_extInputSignals; }

  //------------------------------------------------------------------------------------------------------------------//

  const std::set<SigName>& CGEngine::getExtOutputSignals() const { return m_extOutputSignals; }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::addExtTriggerSignal(const SigName& name)
  {
    assert(m_phase == Phase::CONFIG);
    m_triggerSignals.push_back(name);
    m_triggerEvaluationOnEachExternalInput = false;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::addNode(std::unique_ptr<CGNode>&& nodePtr)
  {
    assert(m_phase == Phase::CONFIG || m_phase == Phase::INIT);
    m_phase = Phase::INIT;
    doAddNode(std::move(nodePtr));
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::addListener(std::unique_ptr<CGListener>&& listenerPtr)
  {
    assert(m_phase == Phase::CONFIG || m_phase == Phase::INIT);
    m_listeners.emplace_back(std::move(listenerPtr));
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool CGEngine::isExternallyTriggered() const { return !m_triggerEvaluationOnEachExternalInput; }

  //------------------------------------------------------------------------------------------------------------------//


  void CGEngine::doAddNode(std::unique_ptr<CGNode>&& nodePtr)
  {
    try
    {
      auto& sigSymIndex = nodePtr->getSigSymIndex();

      if (m_logMode & LOG_MODE_NODE_ADDITION)
        LOG4CXX_INFO(m_logger, "Adding " << nodePtr->getDescr());

      if (nodePtr->isPublishingNode())
      {
        // Check if a node for this signal/symbol already exists
        if (m_publishingNodeMap.emplace(sigSymIndex, nodePtr.get()).second == false)
        {
          THROW_CONFIG_EX("Node already exists.");
        }

        // Check that it's not in the list of input nodes
        if (!nodePtr->isExtInputNode() && m_extInputSignals.find(sigSymIndex.sigName) != m_extInputSignals.end())
          THROW_CONFIG_EX("Signal " << sigSymIndex.sigName << " is configured to be received from outside.");

        // Check that node type is consistent
        auto& sigType = m_sigTypes[nodePtr->getSigName()];
        if (sigType)
        {
          if (sigType != nodePtr->getOutSigType())
            THROW_CONFIG_EX("Node " << nodePtr->getDescr() << " has signal type " << nodePtr->getOutSigType()
                                    << ", however signal " << nodePtr->getSigName()
                                    << " was previously registered with type " << sigType << '.');
        }
        else
        {
          sigType = nodePtr->getOutSigType();
        }

        auto pubHandle = m_engine.registerSignal(m_requestor, nodePtr->getOutSigType(), nodePtr->getSigName());

        if (m_extOutputSignals.find(nodePtr->getSigName()) != m_extOutputSignals.end())
          nodePtr->setupExtPublishing(pubHandle, m_engine.getSigAllocator());
      }
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX(ex, "Cannot add node '" << nodePtr->getDescr() << "' to CGraph");
    }

    nodePtr->getEdges() = std::make_unique<Edges>();

    m_nodes.emplace_back(std::move(nodePtr));
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool CGEngine::isExtInputSignalConfigured(const SigName& sigName)
  {
    return m_extInputSignals.find(sigName) != m_extInputSignals.end();
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::parseGeneralConfig(const tinyxml2::XMLElement& config)
  {
    assert(m_phase == Phase::CONFIG);

    constexpr auto ATTR_INPUT = "Input";
    constexpr auto ATTR_OUTPUT = "Output";
    constexpr auto ATTR_TRIGGERS = "Trigger";
    constexpr auto ATTR_REMOVE_UNUSED_NODES = "RemoveUnusedNodes";
    constexpr auto ATTR_CACHE = "Cache";
    constexpr auto ATTR_LOG = "Log";
    constexpr auto ATTR_PARALLEL_GROUP_EXEC = "ParallelGroups";

    XMLConfig::parseAttribute(config, ATTR_CACHE, m_cache, true);
    XMLConfig::parseAttribute(config, ATTR_REMOVE_UNUSED_NODES, m_rmUnusedNodes, true);

    try
    {
      XMLConfig::parseFlagSetAttribute(
          config, ATTR_LOG, {{"Node", LOG_MODE_NODE_ADDITION}, {"Group", LOG_MODE_GROUP_CONTENTS}}, m_logMode, 0U);
    }
    catch (...)
    {
      bool logNodeAddition = false;
      XMLConfig::parseAttribute(config, ATTR_LOG, logNodeAddition, false);
      if (logNodeAddition)
        m_logMode = LOG_MODE_NODE_ADDITION;
      LOG4CXX_WARN(m_logger,
          "[DEPRECATED] Used deprecated boolean form of '" << ATTR_LOG
                                                           << "' config. Please, replace it with enum list");
    }

    XMLConfig::parseAttribute(config, ATTR_PARALLEL_GROUP_EXEC, m_parallelGroupExecution, true);

    auto parseSigVector = [&config](auto attrName) {
      std::string listStr;
      XMLConfig::parseAttribute(config, attrName, listStr, std::string());
      return util::splitString<SigName>(listStr, ",", true, false);
    };

    auto parseSigSet = [&parseSigVector](auto attrName) {
      auto v = parseSigVector(attrName);
      return std::set<SigName>(v.begin(), v.end());
    };

    m_extInputSignals = parseSigSet(ATTR_INPUT);
    m_extOutputSignals = parseSigSet(ATTR_OUTPUT);
    m_triggerSignals = parseSigVector(ATTR_TRIGGERS);

    // clang-format off
    LOG4CXX_INFO(m_logger,
                  "Config:"
                      "\n  RemoveUnusedNodes: " << m_rmUnusedNodes
                   << "\n  Cache: " << m_cache
                   << "\n  ParallelGroups: " << m_parallelGroupExecution
                   << "\n  Input: " << util::inLine(m_extInputSignals, ", ")
                   << "\n  Triggers: " << util::inLine(m_triggerSignals, ", ")
                   << "\n  Output: " << util::inLine(m_extOutputSignals, ", "));
    // clang-format on
  }

  //------------------------------------------------------------------------------------------------------------------//


  void CGEngine::removeUnusedNodes()
  {
    assert(m_phase == Phase::GRAPH_CONSTRUCTION);

    std::vector<CGNode*> setS;
    setS.reserve(m_nodes.size());

    std::for_each(m_nodes.begin(), m_nodes.end(), [&setS](auto& nodePtr) {
      if (!nodePtr->isSticky() && nodePtr->getEdges()->dependentNodeCount == 0)
        setS.push_back(nodePtr.get());
    });

    while (!setS.empty())
    {
      auto& node = *setS.back();
      setS.pop_back();

      auto& inputNodes = node.getEdges()->inputNodes;
      std::for_each(inputNodes.begin(), inputNodes.end(), [&setS](auto& inputNodeInfo) {
        auto inputNodePtr = std::get<CGNode*>(inputNodeInfo);
        --inputNodePtr->getEdges()->dependentNodeCount;
        if (!inputNodePtr->isSticky() && inputNodePtr->getEdges()->dependentNodeCount == 0)
          setS.emplace_back(inputNodePtr);
      });
    }

    // Remove nodes with no dependents
    m_nodes.erase(
        std::remove_if(m_nodes.begin(), m_nodes.end(),
            [](auto& nodePtr) { return !nodePtr->isSticky() && nodePtr->getEdges()->dependentNodeCount == 0; }),
        m_nodes.end());
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::buildDependentNodeLists()
  {
    assert(m_phase == Phase::GRAPH_CONSTRUCTION);

    std::for_each(m_nodes.begin(), m_nodes.end(), [](auto& nodePtr) {
      auto& inputNodes = nodePtr->getEdges()->inputNodes;

      nodePtr->getEdges()->inputNodeCount += inputNodes.size();

      std::for_each(inputNodes.begin(), inputNodes.end(), [&nodePtr](auto& inputNodeInfo) {
        auto inputNodePtr = std::get<CGNode*>(inputNodeInfo);
        auto isWeak = std::get<bool>(inputNodeInfo);
        inputNodePtr->getEdges()->dependentNodes.emplace_back(nodePtr.get(), isWeak);
      });
    });
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::buildDependentNodePositionLists()
  {
    assert(m_phase == Phase::GRAPH_CONSTRUCTION);

    std::for_each(m_nodes.begin(), m_nodes.end(), [](auto& nodePtr) {
      const auto& dependentNodes = nodePtr->getEdges()->dependentNodes;

      std::vector<NodePosition> posList;
      posList.reserve(dependentNodes.size());

      for (const auto& dependentNodeInfo : dependentNodes)
      {
        auto dependentNodePtr = std::get<CGNode*>(dependentNodeInfo);
        auto isWeak = std::get<bool>(dependentNodeInfo);

        if (!isWeak)
          posList.emplace_back(dependentNodePtr->getNodePosition());
      }

      nodePtr->setDependentPositions(std::move(posList));
    });
  }
  
  void CGEngine::updateGroupPosition(CGNode& node, GroupPosition targetGroup)
  {
    node.setGroupPosition(targetGroup);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::sortNodes()
  {
    assert(m_phase == Phase::GRAPH_CONSTRUCTION);

    std::list<CGNode*> initS;
    std::vector<CGNode*> setS;
    setS.reserve(m_nodes.size() / 2);

    std::for_each(m_nodes.begin(), m_nodes.end(), [&initS](auto& nodePtr) {
      if (nodePtr->getEdges()->inputNodeCount == 0)
        initS.push_back(nodePtr.get());
    });

    GroupPosition nextGroup = 0;
    NodePosition nextPosition = 0;
    for (CGNode* n : initS)
    {
      setS.push_back(n);
      n->setGroupPosition(nextGroup++);

      while (!setS.empty())
      {
        auto nodePtr = setS.back();
        setS.pop_back();

        nodePtr->setNodePosition(nextPosition++);

        auto& dependentNodes = nodePtr->getEdges()->dependentNodes;
        GroupPosition targetGroup = GroupPosition::UNDEFINED;
        std::for_each(dependentNodes.begin(), dependentNodes.end(), [&](auto& dependentNodeInfo) {
          auto dependentNodePtr = std::get<CGNode*>(dependentNodeInfo);
          targetGroup = std::min(targetGroup, dependentNodePtr->getGroupPosition());
          if (--dependentNodePtr->getEdges()->inputNodeCount == 0)
            setS.push_back(dependentNodePtr);
        });
        if (targetGroup == GroupPosition::UNDEFINED)
          targetGroup = nodePtr->getGroupPosition();

        updateGroupPosition(*nodePtr, targetGroup);
        for (auto& dn : dependentNodes)
        {
          auto& dependentNode = *std::get<CGNode*>(dn);
          dependentNode.setGroupPosition(targetGroup);
        }
      }
    }

    if (nextPosition < m_nodes.size())
      THROW_CONFIG_EX("Graph contains cycles!");

    std::sort(m_nodes.begin(), m_nodes.end(),
        [](auto& node1Ptr, auto& node2Ptr) { return node1Ptr->getNodePosition() < node2Ptr->getNodePosition(); });

    // Group renumbering (to skip gaps/limit group number)
    if (m_parallelGroupExecution)
    {
      std::vector<GroupPosition> groupMapping(nextGroup, GroupPosition::UNDEFINED);
      nextGroup = 0;
      for (auto& nodePtr : m_nodes)
      {
        auto pos = nodePtr->getGroupPosition();
        auto& groupNr = groupMapping[pos];
        if (groupNr == GroupPosition::UNDEFINED)
          groupNr = nextGroup++;
        nodePtr->setGroupPosition(groupNr);
      }
    }
    else
    {
      for (auto& nodePtr : m_nodes)
        nodePtr->setGroupPosition(0);
    }
  }

  void CGEngine::fillGroups()
  {
    assert(m_phase == Phase::GRAPH_CONSTRUCTION);

    std::vector<std::unique_ptr<Group>> groups;
    for (const auto& node : m_nodes)
    {
      auto pos = node->getGroupPosition();
      assert(pos != GroupPosition::UNDEFINED);

      for (auto i = groups.size(); i < pos + 1U; ++i)
      {
        groups.push_back(std::make_unique<Group>(*this));
      }
      Group& group = *groups[pos];
      group.nodes.push_back(node->getNodePosition());
    }

    GroupPosition pos = 0;
    for (auto& group : groups)
    {
      group->groupId = pos++;
      group->selectedNodes.reserve(group->nodes.size());
    }
    m_groups = std::move(groups);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::buildExtInputNodeMap()
  {
    assert(m_phase == Phase::GRAPH_CONSTRUCTION);

    auto symbolVenueCapacity = m_engine.getSymbolTable().getSymbolVenueCapacity();

    std::for_each(m_nodes.begin(), m_nodes.end(), [this, symbolVenueCapacity](auto& nodePtr) {
      if (nodePtr->isExtInputNode())
      {
        auto& sigNodeVectorPtr = m_extInputNodeMap[nodePtr->getSigName()];

        if (!sigNodeVectorPtr)
          sigNodeVectorPtr = std::make_unique<std::vector<NodePosition>>(symbolVenueCapacity, NodePosition::UNDEFINED);

        (*sigNodeVectorPtr)[nodePtr->getSymbolVenueIndex()] = nodePtr->getNodePosition();
      }
    });
  }

  //------------------------------------------------------------------------------------------------------------------//

  CGEngine::Group& CGEngine::getGroup(NodePosition position)
  {
    assert(position < m_nodes.size());
    return *m_groups[(m_nodes[position])->getGroupPosition()];
  }

  //------------------------------------------------------------------------------------------------------------------//

  CGEngine::Group& CGEngine::getGroup(const CGNode& node) { return *m_groups[node.getGroupPosition()]; }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::evaluate()
  {
    assert(m_phase == Phase::GRAPH_CONSTRUCTED || m_phase == Phase::RUNNING || m_phase == Phase::RX_STARTED);
    for (auto& group : m_groups)
    {
      std::scoped_lock lock(*group);
      group->doEvaluate();
    }
  }

  //------------------------------------------------------------------------------------------------------------------//


  void CGEngine::evaluate(const std::vector<const CGNode*>& seedNodes)
  {
    assert(m_phase == Phase::RUNNING || m_phase == Phase::RX_STARTED || m_phase == Phase::GRAPH_CONSTRUCTED);
    if (_likely(m_phase == Phase::RUNNING || m_phase == Phase::RX_STARTED || m_phase == Phase::GRAPH_CONSTRUCTED))
    {
      std::vector<std::vector<NodePosition>> seedGroups(m_groups.size());
      for (auto nodePtr : seedNodes)
      {
        auto groupPos = nodePtr->getGroupPosition();
        assert(groupPos < m_groups.size());
        auto nodePosition = nodePtr->getNodePosition();
        assert(nodePosition < m_nodes.size());
        seedGroups[groupPos].push_back(nodePosition);
      }

      for (std::size_t i = 0; i < seedGroups.size(); ++i)
      {
        if (!seedGroups[i].empty())
        {
          Group& group = *m_groups[i];
          std::scoped_lock lock(group);
          group.selectedNodes = seedGroups[i];
          group.doEvaluate();
        }
      }
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::evaluateAll()
  {
    assert(m_phase == Phase::RUNNING || m_phase == Phase::RX_STARTED || m_phase == Phase::GRAPH_CONSTRUCTED);
    if (_likely(m_phase == Phase::RUNNING || m_phase == Phase::RX_STARTED || m_phase == Phase::GRAPH_CONSTRUCTED))
    {
      for (auto& group : m_groups)
      {
        std::scoped_lock lock(*group);
        group->evaluateAll();
      }
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::onExtInputSignal(
      std::vector<NodePosition>& extInputNodes, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr)
  {
#ifndef MUSE2_TSAN
    assert(m_phase == Phase::GRAPH_CONSTRUCTED || m_phase == Phase::RUNNING || m_phase == Phase::RX_STARTED
        || m_phase == Phase::TX_PRE_STOPPED);
#endif
    auto nodePosition = extInputNodes[symbolVenueIndex];

    if (nodePosition != NodePosition::UNDEFINED)
    {
      auto& node = *m_nodes[nodePosition];
      auto& group = getGroup(nodePosition);
      std::scoped_lock lock(group);

      // If a "new value" is not set, the node was never added to the list of selected nodes, so we need to add it.
      if (!node.isExtInputValueSet())
        group.selectedNodes.push_back(nodePosition);

      node.getExtInputValue() = sigPtr;

      //m_lastEvalTime = sigPtr->time;

      if (m_triggerEvaluationOnEachExternalInput)
        group.doEvaluate();
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::onExtTrigger()
  {
#ifndef MUSE2_TSAN
    assert(m_phase == Phase::GRAPH_CONSTRUCTED || m_phase == Phase::RUNNING || m_phase == Phase::RX_STARTED);
#endif
    for (auto& group : m_groups)
    {
      std::scoped_lock lock(*group);
      group->doEvaluate();
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::subscribeToExtInputs()
  {
    assert(m_phase == Phase::GRAPH_CONSTRUCTION);

    subscribeToExtInputSignals();
    subscribeToTriggers();
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::subscribeToExtInputSignals()
  {
    assert(m_phase == Phase::GRAPH_CONSTRUCTION);

    for (auto& item : m_extInputNodeMap)
    {
      auto& sigName = item.first;
      auto extInputNodesVectorPtr = item.second.get();

      if (m_extInputSignals.find(sigName) != m_extInputSignals.end())
      {
        m_engine.subscribe(m_requestor, m_sigTypes[sigName], sigName, SymbolIndex::UNDEFINED, VenueIndex::UNDEFINED,
            [this, extInputNodesVectorPtr](const SigName&, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr) {
              onExtInputSignal(*extInputNodesVectorPtr, symbolVenueIndex, sigPtr);
              return true;
            },
            {});
      }
    }
  }

  //------------------------------------------------------------------------------------------------------------------//


  void CGEngine::subscribeToTriggers()
  {
    assert(m_phase == Phase::GRAPH_CONSTRUCTION);

    for (auto& sigName : m_triggerSignals)
    {
      m_engine.subscribe(m_requestor, {}, sigName, SymbolIndex::UNDEFINED, VenueIndex::UNDEFINED,
          [this](const SigName&, SymbolVenueIndex, const SigPtr&) {
            onExtTrigger();
            return true;
          },
          {});
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::initNodesValues()
  {
    assert(m_phase == Phase::GRAPH_CONSTRUCTION);

    for (auto& nodePtr : m_nodes)
    {
      if (nodePtr->isPublishingNode())
        nodePtr->initValue();
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  const CGNode* CGEngine::getInputNode(CGNode& askingNode, const SigType& sigType, const SigSymIndex& sigSymIndex,
      bool isWeak, const std::function<std::unique_ptr<CGNode>(CGEngine&, const SigSymIndex&)>* extNodeCreatorPtr)
  {
    assert(m_phase == Phase::INPUTS_SETUP);

    auto itr = m_publishingNodeMap.find(sigSymIndex);

    CGNode* inputNodePtr;

    if (itr != m_publishingNodeMap.end())
    {
      inputNodePtr = itr->second;

      if (sigType && inputNodePtr->getOutSigType() != sigType)
        THROW_EX(RuntimeException,
            "Node " << askingNode.getDescr() << " expects input signal " << sigSymIndex.sigName << " to be of type "
                    << sigType << "; however, it is of type " << inputNodePtr->getOutSigType());

      // Check if node is already added
      auto& inputNodes = askingNode.getEdges()->inputNodes;
      auto it = std::find_if(inputNodes.begin(), inputNodes.end(),
          [inputNodePtr](const auto& t) { return std::get<CGNode*>(t) == inputNodePtr; });
      if (it != inputNodes.end())
      {
        // Was already added before with the same "weak"
        if (std::get<bool>(*it) != isWeak)
        {
          THROW_EX(RuntimeException,
              "Node " << askingNode.getDescr() << " already has input node " << inputNodePtr->getDescr()
                      << " with link type '" << (isWeak ? "regular" : "weak") << "' (new type is '"
                      << (isWeak ? "weak" : "regular") << '\'');
        }
        return inputNodePtr;
      }
    }
    else if (extNodeCreatorPtr && isExtInputSignalConfigured(sigSymIndex.sigName))
    {
      auto nodeUniquePtr = (*extNodeCreatorPtr)(*this, sigSymIndex);
      inputNodePtr = nodeUniquePtr.get();
      doAddNode(std::move(nodeUniquePtr));
    }
    else
    {
      return nullptr;
    }

    askingNode.getEdges()->inputNodes.emplace_back(inputNodePtr, isWeak);
    ++inputNodePtr->getEdges()->dependentNodeCount;

    return inputNodePtr;
  }

  //------------------------------------------------------------------------------------------------------------------//

  /*std::vector<const CGNode*> CGEngine::getNodes() const
  {
    assert(m_phas---------------//

  /*std::vector<const CGNode*> CGEngine::getNodes() const
  {
    assert(m_phase == Phase::GRAPH_CONSTRUCTION);

    std::vector<const CGNode*> nodes;
    nodes.reserve(m_nodes.size());

    std::transform(m_nodes.begin(), m_nodes.end(), std::back_inserter(nodes), [](auto& uniquePtr) { return uniquePtr->get(); });

    return nodes;
  }*/

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::initListeners()
  {
    assert(m_phase == Phase::GRAPH_CONSTRUCTION);

    std::for_each(m_listeners.begin(), m_listeners.end(),
        [this](auto& listenerPtr) { listenerPtr->onInitialize(m_groups.size(), m_nodes); });
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::logLatencies() const
  {
#ifdef MUSE2_CGENGINE_LATENCY_STAT
    std::array<std::tuple<uint64_t, uint64_t>, Group::LATENCY_BUCKET_COUNT> generalLatencyBuckets;
    for (const auto& group : m_groups)
    {
      std::scoped_lock lock(*group);
      group->logLatencies();
      for (std::size_t i = 0; i < group->latencyBuckets.size(); ++i)
      {
        auto [len, count] = group->latencyBuckets[i];
        auto& [genLen, genCount] = generalLatencyBuckets[i];
        genLen += len;
        genCount += count;
      }
    }

    std::size_t bucketIndex = 0;

    for (auto& bucket : generalLatencyBuckets)
    {
      if (std::get<1>(bucket) != 0)
      {
        auto bucketRangeStart = bucketIndex * Group::EVAL_SIZE_PER_LATENCY_BUCKET;
        LOG4CXX_INFO(m_logger,
            "Latency summary [" << bucketRangeStart << '-'
                                << (bucketRangeStart + Group::EVAL_SIZE_PER_LATENCY_BUCKET - 1)
                                << "]: " << std::get<1>(bucket) << " samples, "
                                << (std::get<0>(bucket) / std::get<1>(bucket)) << "us");
      }

      ++bucketIndex;
    }
#endif // MUSE2_CGENGINE_LATENCY_STAT
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::startRx()
  {
    assert(m_phase == Phase::GRAPH_CONSTRUCTED);

    for (auto& nodePtr : m_nodes)
      nodePtr->startRx();

    m_phase = Phase::RX_STARTED;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::startTx()
  {
    assert(m_phase == Phase::RX_STARTED);

    for (auto& nodePtr : m_nodes)
      nodePtr->startTx();

    m_phase = Phase::RUNNING;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::preStopRx()
  {
    assert(m_phase == Phase::TX_STOPPED);

    for (auto& nodePtr : m_nodes)
      nodePtr->preStopRx();

    m_phase = Phase::RX_PRE_STOPPED;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::preStopTx()
  {
    assert(m_phase == Phase::GRAPH_CONSTRUCTED || m_phase == Phase::RUNNING);

    for (auto& nodePtr : m_nodes)
      nodePtr->preStopTx();

    m_phase = Phase::TX_PRE_STOPPED;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::stopRx()
  {
    assert(m_phase == Phase::RX_PRE_STOPPED);

    for (auto& nodePtr : m_nodes)
      nodePtr->stopRx();

    m_phase = Phase::RX_STOPPED;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::stopTx()
  {
    assert(m_phase == Phase::TX_PRE_STOPPED);

    for (auto& nodePtr : m_nodes)
      nodePtr->stopTx();

    m_phase = Phase::TX_STOPPED;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::preSelectNodes()
  {
    for (auto& nodePtr : m_nodes)
    {
      if (nodePtr->isExtInputNode())
      {
        Group& group = getGroup(*nodePtr);
        nodePtr->m_selNodeCache = group.preSelectNodes(nodePtr->getNodePosition());
      }
    }
    //resetAllSelectedEvalSeq();
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::resetAllSelectedEvalSeq()
  {
    for (auto& nodePtr : m_nodes)
      nodePtr->setSelectedEvalSeq(INVALID_EVAL_SEQ);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::start()
  {
    assert(m_phase == Phase::GRAPH_CONSTRUCTED);

    startRx();
    startTx();
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CGEngine::stop()
  {
    assert(m_phase == Phase::RUNNING);

    preStopTx();
    stopTx();
    preStopRx();
    stopRx();
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::string CGEngine::getDescr(const SigSymIndex& sigSymIndex)
  {
    std::stringstream ss;

    ss << sigSymIndex.sigName << '/';

    auto& symbolTable = getEngine().getSymbolTable();

    if (symbolTable.isValidIndex(sigSymIndex.symbolVenueIndex))
      ss << symbolTable.getSymbolVenueRef(sigSymIndex.symbolVenueIndex);
    else
      ss << 'i' << sigSymIndex.symbolVenueIndex;

    return ss.str();
  }
  
}