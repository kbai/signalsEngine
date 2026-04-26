#include "GroupNodeBase.hpp"

#include <Muse2/Common/XMLConfig.hpp>

#include <Muse2/Util/Misc.hpp>

#include <set>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  void GroupNodeBase::initGroupInfos()
  {
    auto maxSymbolIndex = m_engine.getSymbolTable().getSymbolVenueCapacity();

    m_groupInfos.reserve(maxSymbolIndex);

    auto sigCount = m_groupSigNames.size();
    assert(sigCount);

    for (auto i = maxSymbolIndex; i > 0; i--)
      m_groupInfos.emplace_back(sigCount);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void GroupNodeBase::subscribeGroup(GroupTrigger groupTrigger, const SigTypes& sigTypes, const SigNames& sigNames,
      const SigGroupCallback& sigGroupCallback, const BadSignalCallback& badSignalCallback, uint16_t optBitmap,
      const SigName& triggerSig)
  {
    if (!m_groupSigNames.empty())
      throw RuntimeException("Already subscribed for a group.");

    m_groupTrigger = groupTrigger;
    m_groupSigNames = sigNames;
    m_groupOpts = optBitmap;

    if (!sigTypes.empty() && sigNames.size() != sigTypes.size())

      throw RuntimeException("Vectors of signal names and signal types must be of the same size.");

    m_sigGroupCallback = sigGroupCallback;

    initGroupInfos();

    for (std::size_t i = 0; i < sigNames.size(); i++)
    {
      subscribe(
          sigTypes.empty() ? SigType() : sigTypes[i], sigNames[i], SymbolIndex::UNDEFINED, VenueIndex::UNDEFINED,
          [this, i](const SigName&, SymbolVenueIndex symbolIndex, const SigPtr& sigDataPtr) {
            onSignal(i, symbolIndex, sigDataPtr);
            return true;
          },
          badSignalCallback);
    }

    if (groupTrigger == GroupTrigger::ON_SIGNAL)
    {
      subscribe(SigType(), triggerSig, SymbolIndex::UNDEFINED, VenueIndex::UNDEFINED,
          [this](const SigName&, SymbolVenueIndex symbolIndex, const SigPtr&) {
            this->onGroupTrigger(symbolIndex);
            return true;
          },
          {});
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void GroupNodeBase::subscribeGroup(const SigType& sigType, const GroupParams& groupParams,
      const SigGroupCallback& sigGroupCallback, const BadSignalCallback& badSignalCallback)
  {
    subscribeGroup(groupParams.trigger, std::vector<SigType>(groupParams.sigNames.size(), sigType),
        groupParams.sigNames, sigGroupCallback, badSignalCallback, groupParams.optBitmap, groupParams.triggerSig);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void GroupNodeBase::onSignal(std::size_t index, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr)
  {
    auto& sigGroup = m_groupInfos[symbolVenueIndex];

    std::scoped_lock slock(sigGroup.mutex);

    auto& s = sigGroup.signals[index];

    if (s && (m_groupOpts & GROUPOPT_CLEAR_ON_DUP))
      sigGroup.clear();

    sigGroup.addSignal(index, sigPtr);

    if (m_groupTrigger == GroupTrigger::ON_FILL && sigGroup.isFilled())
    {
      // TODO: copy signals to a temporary and release slock??
      m_sigGroupCallback(symbolVenueIndex, sigGroup.signals);

      if (!(m_groupOpts & GROUPOPT_DONT_CLEAR_AFTER_CALLBACK))
        sigGroup.clear();
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void GroupNodeBase::onGroupTrigger(SymbolVenueIndex symbolIndex)
  {
    assert(symbolIndex != SymbolVenueIndex::UNDEFINED);

    auto& sigGroup = m_groupInfos[symbolIndex];

    std::scoped_lock slock(sigGroup.mutex);

    // TODO: copy signals to a temporary and release slock??
    m_sigGroupCallback(symbolIndex, sigGroup.signals);

    if (!(m_groupOpts & GROUPOPT_DONT_CLEAR_AFTER_CALLBACK))
      sigGroup.clear();
  }

  //------------------------------------------------------------------------------------------------------------------//

  void GroupNodeBase::SigGroup::clear()
  {
    for (auto& sigNameData : signals)
      sigNameData.reset();

    filled = 0;
  }

  //------------------------------------------------------------------------------------------------------------------//

  GroupNodeBase::GroupParams GroupNodeBase::parseSignalGroup(const std::string_view& elemName) const
  {
    GroupParams groupParams;
    groupParams.optBitmap = 0;

    groupParams.sigNames
        = XMLConfig::parseListConfig<SigName, true>(*m_configPtr, elemName, m_engine, XMLConfig::OPT_REQUIRED);

    auto elemPtr = m_configPtr->FirstChildElement(elemName.data());
    assert(elemPtr);

    constexpr auto ATTR_TRIGGER_ON = "TriggerOn";
    constexpr auto ATTR_TRIGGER_SIG = "TriggerSig";
    constexpr auto ATTR_CLEAR_AFTER_CALLBACK = "ClearAfterCallback";
    constexpr auto ATTR_CLEAR_ON_DUP = "ClearOnDup";

    const std::vector<std::tuple<GroupTrigger, std::string>> groupTriggerEnumMap
        = {{GroupTrigger::ON_SIGNAL, "signal"}, {GroupTrigger::ON_FILL, "fill"}};

    XMLConfig::parseEnumAttribute(
        *elemPtr, ATTR_TRIGGER_ON, groupTriggerEnumMap, groupParams.trigger, GroupTrigger::ON_FILL);

    bool clearAfterCallback;
    XMLConfig::parseAttribute(*elemPtr, ATTR_CLEAR_AFTER_CALLBACK, clearAfterCallback, true);
    if (!clearAfterCallback)
      groupParams.optBitmap |= GROUPOPT_DONT_CLEAR_AFTER_CALLBACK;

    bool clearOnDup;
    XMLConfig::parseAttribute(*elemPtr, ATTR_CLEAR_ON_DUP, clearOnDup, false);
    if (clearOnDup)
      groupParams.optBitmap |= GROUPOPT_CLEAR_ON_DUP;

    switch (groupParams.trigger)
    {
      case GroupTrigger::ON_SIGNAL:
        XMLConfig::parseAttribute(*elemPtr, ATTR_TRIGGER_SIG, groupParams.triggerSig);
        break;

      case GroupTrigger::ON_FILL: break;
    }

    return groupParams;
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
