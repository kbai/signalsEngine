#include "ShmemPublisher.hpp"

#include <Muse2/Common/Registry.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  template <class T>
  ShmemPublisherBase<T>::ShmemPublisherBase(Engine& engine, const tinyxml2::XMLElement& config)
    : NodeBase(engine, config)
  {
    if (m_engine.isExported() == false)
      THROW_CONFIG_EX_XML("Data exporting is not enabled.", config);

    constexpr uint32_t DEFAULT_RB_CAPACITY = 1024;

    constexpr auto ATTR_SHNAME = "ShName";
    constexpr auto ATTR_CAPACITY = "Capacity";
    constexpr auto ATTR_VENUELESS_ONLY = "VenuelessOnly";

    XMLConfig::parseAttribute(config, ATTR_SHNAME, m_shName, m_name);
    XMLConfig::parseAttribute(config, ATTR_CAPACITY, m_rbCapacity, DEFAULT_RB_CAPACITY);
    XMLConfig::parseAttribute(config, ATTR_VENUELESS_ONLY, m_venuelessSlotsOnly, false);

    if (m_shName.empty())
      THROW_CONFIG_EX_XML("Attribute " << ATTR_SHNAME << " is not specified.", config);

    m_inputSpec = parseSigSymList();
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <class T>
  void ShmemPublisherBase<T>::onSignalReg(const SigName& sigName, const SigType&)
  {
    for (auto& sigSym : m_inputSpec)
    {
      if (sigSym.sigNameOrRegex.match(sigName))
      {
        if (std::find(m_inputSigNames.begin(), m_inputSigNames.end(), sigName) == m_inputSigNames.end())
        {
          m_inputSigNames.push_back(sigName);
          subscribe(sigName, sigSym.symbolVenue, m_inputSigNames.size() - 1);
        }
      }
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <class T>
  void ShmemPublisherBase<T>::postInitialize()
  {
    std::vector<SigSpec> sigSpecs;
    sigSpecs.reserve(m_inputSigNames.size());

    for (const auto& sigName : m_inputSigNames)
    {
      const auto sigInfoPtr = m_engine.getSigInfo(sigName);
      assert(sigInfoPtr != nullptr);

      sigSpecs.push_back({sigName, sigInfoPtr->sigTypeInfo->sigType, sigInfoPtr->maxSigSize});
    }

    createRingBuffer(sigSpecs);

    LOG4CXX_INFO(m_logger, "Created Ring Buffer '" << m_shName << "'.");
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <class T>
  void ShmemPublisherBase<T>::subscribe(const SigName& sigName, const SymbolVenue& symbolVenue, uint32_t sigIndex)
  {
    auto& symbolTable = m_engine.getSymbolTable();

    NodeBase::subscribe(
        sigName, symbolTable.getSymbolIndexCheckWildcard(symbolVenue.symbol),
        symbolTable.getVenueIndexCheckWildcard(symbolVenue.venue),
        [sigIndex, this](const SigName&, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr) {
          onSignal(sigIndex, symbolVenueIndex, sigPtr);
          return true;
        },
        [sigIndex, this](const SigName&, SymbolVenueIndex symbolVenueIndex, NanoTimestamp time) {
          onBadSignal(sigIndex, symbolVenueIndex, time);
        });
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <class T>
  void ShmemPublisherBase<T>::onSignal(uint32_t sigIndex, SymbolVenueIndex symbolIndex, const SigPtr& sigPtr)
  {
    m_rb.push(sigIndex, symbolIndex, *sigPtr);
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <class T>
  void ShmemPublisherBase<T>::onBadSignal(uint32_t sigIndex, SymbolVenueIndex symbolIndex, NanoTimestamp time)
  {
    m_rb.pushBad(sigIndex, symbolIndex, time);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ShmemPublisher::createRingBuffer(const std::vector<SigSpec>& sigSpecs)
  {
    try
    {
      switch (m_engine.getStartupMode())
      {
        case StartupMode::NEW:
          m_rb = SigRingBuffer(SharedNew(), m_engine.getInstance(), m_shName, m_rbCapacity, sigSpecs, true);
          break;

        case StartupMode::FORCE_NEW:
          m_rb = SigRingBuffer(SharedNew(), m_engine.getInstance(), m_shName, m_rbCapacity, sigSpecs, false);
          break;

        case StartupMode::RESUME:
          m_rb = SigRingBuffer(SharedResume(), m_engine.getInstance(), m_shName, m_rbCapacity, sigSpecs);
          break;

        default: assert(0);
      }
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX_XML(ex, "Could not create Ring Buffer '" << m_shName << "'.", *m_configPtr);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ShmemConflPublisher::createRingBuffer(const std::vector<SigSpec>& sigSpecs)
  {
    try
    {
      auto& symbolTable = m_engine.getSymbolTable();
      auto capacity = m_venuelessSlotsOnly ? symbolTable.getSymbolCapacity() : symbolTable.getSymbolVenueCapacity();

      switch (m_engine.getStartupMode())
      {
        case StartupMode::NEW:
          m_rb = SigConflRingBuffer(
              SharedNew(), m_engine.getInstance(), m_shName, m_rbCapacity, capacity, sigSpecs, true);
          LOG4CXX_INFO(m_logger, "Created Ring Buffer '" << m_shName << "'.");
          break;

        case StartupMode::FORCE_NEW:
          m_rb = SigConflRingBuffer(
              SharedNew(), m_engine.getInstance(), m_shName, m_rbCapacity, capacity, sigSpecs, false);
          LOG4CXX_INFO(m_logger, "Created Ring Buffer '" << m_shName << "'.");
          break;

        case StartupMode::RESUME:
          m_rb = SigConflRingBuffer(SharedResume(), m_engine.getInstance(), m_shName, m_rbCapacity, capacity, sigSpecs);
          LOG4CXX_INFO(m_logger, "Resumed Ring Buffer '" << m_shName << "'.");
          break;

        default: assert(0);
      }
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX_XML(ex, "Could not create Confl Ring Buffer '" << m_name << "'.", *m_configPtr);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  ShmemPublisher::ShmemPublisher(Engine& engine, const tinyxml2::XMLElement& config)
    : ShmemPublisherBase(engine, config)
  {}

  //------------------------------------------------------------------------------------------------------------------//

  ShmemConflPublisher::ShmemConflPublisher(Engine& engine, const tinyxml2::XMLElement& config)
    : ShmemPublisherBase(engine, config)
  {}

  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_NODE_TYPE({}, "ShmemPublisher", [](Engine& engine, const tinyxml2::XMLElement& config) {
    return std::make_unique<ShmemPublisher>(engine, config);
  });

  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_NODE_TYPE({}, "ShmemConflPublisher", [](Engine& engine, const tinyxml2::XMLElement& config) {
    return std::make_unique<ShmemConflPublisher>(engine, config);
  });

  //------------------------------------------------------------------------------------------------------------------//
} // namespace muse2::comp
