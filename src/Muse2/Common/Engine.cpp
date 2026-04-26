#include "Engine.hpp"

#include <log4cxx/logger.h>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  namespace
  {
    log4cxx::LoggerPtr g_logger = log4cxx::Logger::getLogger("Engine");
  } // end namespace

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const StartupMode& st)
  {
    switch (st)
    {
      case StartupMode::NEW: os << "new"; break;
      case StartupMode::RESUME: os << "resume"; break;
      case StartupMode::FORCE_NEW: os << "force-new"; break;
    }

    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::istream& operator>>(std::istream& is, StartupMode& st)
  {
    std::string tok;
    is >> tok;

    if (tok == "new")
      st = StartupMode::NEW;
    else if (tok == "resume")
      st = StartupMode::RESUME;
    else if (tok == "force-new")
      st = StartupMode::FORCE_NEW;
    else
      is.setstate(std::ios_base::failbit);

    return is;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Dispatcher::dispatch(SymbolVenueIndex symbolVenueIndex, const muse2::SigPtr& sigDataPtr) const noexcept
  {
    const SymCallback* cbPtr;

    try
    {
      auto size = m_sigCallbacks.size();
      for (decltype(size) i = 0; i < size; i++)
      {
        cbPtr = &m_sigCallbacks[i];

        if ((!cbPtr->symbolIndex.ok() || m_symbolTable.toSymbolIndex(symbolVenueIndex) == cbPtr->symbolIndex)
            && (!cbPtr->venueIndex.ok() || m_symbolTable.toVenueIndex(symbolVenueIndex) == cbPtr->venueIndex))
        {
          if (!cbPtr->signalCallback(m_sigName, symbolVenueIndex, sigDataPtr))
            break;
        }
      }
    }
    catch (const std::exception& ex)
    {
      LOG4CXX_ERROR(g_logger,
          "Error dispatching '" << m_sigName << "' to " << cbPtr->node.getName() << " [" << ex.what() << "].");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Dispatcher::dispatchBad(SymbolVenueIndex symbolVenueIndex, NanoTimestamp time) const noexcept
  {
    const BadSymCallback* cbPtr;

    try
    {
      auto size = m_badSigCallbacks.size();
      for (decltype(size) i = 0; i < size; i++)
      {
        cbPtr = &m_badSigCallbacks[i];

        if ((!cbPtr->symbolIndex.ok() || m_symbolTable.toSymbolIndex(symbolVenueIndex) == cbPtr->symbolIndex)
            && (!cbPtr->venueIndex.ok() || m_symbolTable.toVenueIndex(symbolVenueIndex) == cbPtr->venueIndex))
          cbPtr->signalCallback(m_sigName, symbolVenueIndex, time);
      }
    }
    catch (const std::exception& ex)
    {
      LOG4CXX_ERROR(g_logger,
          "Error dispatching bad '" << m_sigName << "' to " << cbPtr->node.getName() << " [" << ex.what() << "].");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Dispatcher::addCallback(
      SymbolIndex symbolIndex, VenueIndex venueIndex, const SignalCallback& signalCallback, const Node& node)
  {
    m_sigCallbacks.push_back({symbolIndex, venueIndex, signalCallback, node});
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Dispatcher::addCallback(
      SymbolIndex symbolIndex, VenueIndex venueIndex, const BadSignalCallback& badSignalCallback, const Node& node)
  {
    m_badSigCallbacks.push_back({symbolIndex, venueIndex, badSignalCallback, node});
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
