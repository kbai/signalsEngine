#include "ShmemLVCPublisher.hpp"

#include <Muse2/Common/Registry.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  ShmemLVCPublisher::ShmemLVCPublisher(Engine& engine, const tinyxml2::XMLElement& config) : NodeBase(engine, config)
  {
    if (m_engine.isExported() == false)
      THROW_CONFIG_EX_XML("Data exporting is not enabled.", config);

    constexpr auto ATTR_VENUELESS_ONLY = "VenuelessOnly";
    constexpr auto ATTR_CLEAR_ON_RESUME = "ClearOnResume";

    XMLConfig::parseAttribute(config, ATTR_VENUELESS_ONLY, m_venuelessOnly, false);
    XMLConfig::parseAttribute(config, ATTR_CLEAR_ON_RESUME, m_clearOnResume, true);

    auto sigSyms = parseSigSymList(true);

    if (m_venuelessOnly)
    {
      for (auto& sigSym : sigSyms)
      {
        if (!sigSym.symbolVenue.venue.empty())
        {
          THROW_CONFIG_EX_XML("Subscribing for symbol/venue '"
                  << sigSym.symbolVenue << "' when only venue-less subscriptions "
                  << "are allowed (attribute " << ATTR_VENUELESS_ONLY << " is set to true).",
              config);
        }
      }
    }

    auto inSigNamePtr = sigSyms[0].sigNameOrRegex.getSigName();
    assert(inSigNamePtr);
    m_inSigName = *inSigNamePtr;

    subscribe(sigSyms, MEMBER_SIGNAL_CB(onSignal), MEMBER_BAD_SIGNAL_CB(onBadSignal));
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ShmemLVCPublisher::postInitialize()
  {
    auto sigInfoPtr = m_engine.getSigInfo(m_inSigName);
    if (!sigInfoPtr)
    {
      LOG4CXX_WARN(m_logger, "Signal '" << m_inSigName << "' is not published, so no LVC will be created.");
      return;
    }

    try
    {
      auto capacity = m_venuelessOnly ? m_symbolTable.getSymbolCapacity() : m_symbolTable.getSymbolVenueCapacity();

      switch (m_engine.getStartupMode())
      {
        case StartupMode::NEW:
          m_lvc = SigLVC(SharedNew(), m_engine.getInstance(),
              {m_inSigName, sigInfoPtr->sigTypeInfo->sigType, sigInfoPtr->maxSigSize}, capacity, true);
          break;

        case StartupMode::FORCE_NEW:
          m_lvc = SigLVC(SharedNew(), m_engine.getInstance(),
              {m_inSigName, sigInfoPtr->sigTypeInfo->sigType, sigInfoPtr->maxSigSize}, capacity, false);
          break;

        case StartupMode::RESUME:
          m_lvc = SigLVC(SharedResume(), m_engine.getInstance(),
              {m_inSigName, sigInfoPtr->sigTypeInfo->sigType, sigInfoPtr->maxSigSize}, capacity);

          if (m_clearOnResume)
          {
            for (uint32_t si = 0; si < capacity; si++)
              m_lvc.clear(si);
          }

          break;

        default: assert(0);
      }
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX_XML(ex, "Could not create LVC for signal '" << m_inSigName << "'.", *m_configPtr);
    }

    LOG4CXX_INFO(m_logger, "Created LVC for signal '" << m_inSigName << "'.");
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool ShmemLVCPublisher::onSignal(const SigName&, SymbolVenueIndex symbolIndex, const SigPtr& sigPtr)
  {
    if (!m_venuelessOnly || m_symbolTable.isVenueless(symbolIndex))
      m_lvc.write(symbolIndex, *sigPtr);
    return true;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ShmemLVCPublisher::onBadSignal(const SigName&, SymbolVenueIndex symbolIndex, NanoTimestamp)
  {
    if (!m_venuelessOnly || m_symbolTable.isVenueless(symbolIndex))
      m_lvc.clear(symbolIndex);
  }

  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_NODE_TYPE({}, "ShmemLVCPublisher", [](Engine& engine, const tinyxml2::XMLElement& config) {
    return std::make_unique<ShmemLVCPublisher>(engine, config);
  });

  //------------------------------------------------------------------------------------------------------------------//
