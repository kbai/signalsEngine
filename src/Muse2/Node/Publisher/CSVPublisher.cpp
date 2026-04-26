#include "CSVPublisher.hpp"

#include <Muse2/Common/MarketDataIO.hpp>

#include <fstream>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  CSVPublisher::CSVPublisher(Engine& engine, const tinyxml2::XMLElement& config)
    : GroupNodeBase(engine, config),
      m_registry(getRegistry()),
      m_symbolTable(engine.getSymbolTable()),
      m_outputTimeShift(engine.getOutputTimeShift())
  {

    constexpr auto ATTR_FILE = "File";
    constexpr auto ATTR_PRINT_DATE = "PrintDate";
    constexpr auto ATTR_SUBSECOND_DIGITS = "SubSecondDigits";
    constexpr auto ATTR_PENNY_DIGITS = "PennyDigits";

    std::filesystem::path filePath;

    bool hasFileName = XMLConfig::pa'6TfrmatAttribute(
        config, ATTR_FILE, filePath, std::filesystem::path(), m_engine.getFormatMap());
    XMLConfig::parseAttribute(config, ATTR_PRINT_DATE, m_printDate, false);
    XMLConfig::parseAttribute(config, ATTR_SUBSECOND_DIGITS, m_subsecondDigits, uint32_t(3));
    XMLConfig::parseAttribute(config, ATTR_PENNY_DIGITS, m_pennyDigits, uint32_t(4));

    bool hasNonGroupInputs = config.FirstChildElement(ELEM_INPUT);
    m_hasGroupInputs = config.FirstChildElement(ELEM_INPUT_GROUP);

    if (hasNonGroupInputs && m_hasGroupInputs)
      THROW_CONFIG_EX_XML("Cannot subscribe to individual signals and signal groups at the same time.", config);

    if (hasNonGroupInputs || !m_hasGroupInputs)
      subscribe(parseSigSymList(), MEMBER_SIGNAL_CB(onSignal), MEMBER_BAD_SIGNAL_CB(onBadSignal));
    else
    {
      m_groupParams = parseSignalGroup();
      subscribeGroup(SigType(), m_groupParams, MEMBER_SIGNAL_GROUP_CB(onGroup), MEMBER_BAD_SIGNAL_CB(onBadSignal));
    }

    // Open file if specified

    if (hasFileName)
    {
      m_streamPtr = new std::ofstream(filePath, std::ios::out | std::ios::trunc | std::ios::binary);
      if (!*m_streamPtr)
      {
        THROW_CONFIG_EX_XML("Could not open file '" << filePath.string() << "' for writing.", config);
      }

      m_isFstream = true;

      (*m_streamPtr) << TimeShift(m_outputTimeShift) << PrintDate(m_printDate) << SubSecondDigits(m_subsecondDigits)
                     << PennyDigits(m_pennyDigits);
    }
    else
    {
      m_streamPtr = &std::cout;
      m_isFstream = false;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  /* bool CSVPublisher::areSameTypeDims(const std::vector<SigName>& sigNames)
  {
    SigType sigType;
    SigDims sigDims;

    for (const auto& sigName : sigNames)
    {
      auto sigInfoPtr = m_engine.getSigInfo(sigName);

      if (sigType && (sigInfoPtr->sigTypeInfo->sigType != sigType || sigInfoPtr->sigDims != sigDims))
        return false;

      sigType = sigInfoPtr->sigTypeInfo->sigType;
      sigDims = sigInfoPtr->sigDims;
    }

    return true;
  }*/

  //------------------------------------------------------------------------------------------------------------------//

  void CSVPublisher::postInitialize()
  {
    /*auto subSigs = m_engine.getSubscribedSignals(*this);

    if (subSigs.empty())
      return;

    if (!m_hasGroupInputs)
    {
      if (areSameTypeDims(subSigs))
      {
        auto sigInfoPtr = m_engine.getSigInfo(subSigs[0]);

        (*m_streamPtr) << "Signal,Symbol,Time";

        auto headerItems = sigInfoPtr->sigTypeInfo->csvHeaderGetter(sigInfoPtr->sigDims);
        std::for_each(headerItems.begin(), headerItems.end(), [this](const auto& h) { (*m_streamPtr) << ',' << h; });

        (*m_streamPtr) << '\n';
      }
      else
      {
        (*m_streamPtr) << "#Columns:\n";

        for (const auto& sigName : subSigs)
        {
          (*m_streamPtr) << "#" << sigName << ": Signal,Symbol,Time";

          auto sigInfoPtr = m_engine.getSigInfo(sigName);

          auto headerItems = sigInfoPtr->sigTypeInfo->csvHeaderGetter(sigInfoPtr->sigDims);
          std::for_each(headerItems.begin(), headerItems.end(), [this](const auto& h) { (*m_streamPtr) << ',' << h; });

          (*m_streamPtr) << '\n';
        }
      }
    }
    else
    {
      (*m_streamPtr) << ',';

      std::vector<std::string> headers;

      for (auto& sigName : m_groupParams.sigNames)
      {
        (*m_streamPtr) << sigName;
        auto sigInfoPtr = m_engine.getSigInfo(sigName);
        if (sigInfoPtr)
        {
          auto hh = sigInfoPtr->sigTypeInfo->csvHeaderGetter({});

          for (auto& h : hh)
          {
            (*m_streamPtr) << ',';
            headers.push_back(h);
          }
        }
        else
        {
          THROW_CONFIG_EX_XML("Signal '" << sigName << "' is not published.", *m_configPtr);
        }
      }

      (*m_streamPtr) << "\nSymbol," << util::joinStrings(headers, ",") << '\n';
    }*/
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CSVPublisher::stopRx()
  {
    if (m_isFstream && m_streamPtr)
    {
      dynamic_cast<std::ofstream*>(m_streamPtr)->close();
      delete m_streamPtr;
      m_streamPtr = nullptr;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool CSVPublisher::onSignal(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr)
  {
    auto sigTypeInfoPtr = m_registry.getSigTypeInfo(sigPtr->typeId);

    std::scoped_lock lock(m_mutex);

    if (!m_isFstream)
      (*m_streamPtr) << TimeShift(m_outputTimeShift) << PrintDate(m_printDate) << SubSecondDigits(m_subsecondDigits)
                     << PennyDigits(m_pennyDigits);

    (*m_streamPtr)  << sigName << ',';

    if (symbolVenueIndex.ok())
      (*m_streamPtr) << m_symbolTable.getSymbolVenueRef(symbolVenueIndex);

    (*m_streamPtr) << ',' << sigPtr->time << ',';

    if (_likely(sigTypeInfoPtr && sigTypeInfoPtr->csvPrinter))
      sigTypeInfoPtr->csvPrinter(*m_streamPtr, *sigPtr);
    else
      (*m_streamPtr) << "<no printer found>";

    (*m_streamPtr) << std::endl;

    return true;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CSVPublisher::onGroup(SymbolVenueIndex symbolVenueIndex, const std::vector<SigPtr>& sigs)
  {
    std::scoped_lock lock(m_mutex);

    if (!m_isFstream)
      (*m_streamPtr) << TimeShift(m_outputTimeShift) << PrintDate(m_printDate) << SubSecondDigits(m_subsecondDigits)
                     << PennyDigits(m_pennyDigits);

    (*m_streamPtr) << m_symbolTable.getSymbolVenueRef(symbolVenueIndex);

    for (auto& sigPtr : sigs)
    {
      if (sigPtr)
      {
        auto& sig = *sigPtr;
        auto sigTypeInfoPtr = m_registry.getSigTypeInfo(sig.typeId);

        if (_likely(sigTypeInfoPtr->csvPrinter))
        {
          (*m_streamPtr) << ',';
          sigTypeInfoPtr->csvPrinter(*m_streamPtr, sig);
        }
        else
        {
          // TODO: print correctly
          (*m_streamPtr) << ",<signal has no csv printer>";
        }
      }
      else
      {
        // TODO: print correctly
        (*m_streamPtr) << ",<no signal>";
      }
    }

    (*m_streamPtr) << std::endl;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void CSVPublisher::onBadSignal(const SigName& sigName, SymbolVenueIndex symbolIndex, NanoTimestamp time)
  {
    std::scoped_lock lock(m_mutex);

    if (!m_isFstream)
      (*m_streamPtr) << TimeShift(m_outputTimeShift);

    (*m_streamPtr) << sigName << ',';

    if (symbolIndex.ok())
      (*m_streamPtr) << m_symbolTable.getSymbolVenueRef(symbolIndex);

    (*m_streamPtr) << ',' << time << ",<bad signal>";
  }

  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_NODE_TYPE({}, "CSVPublisher", [](Engine& engine, const tinyxml2::XMLElement& config) {
    return std::make_unique<CSVPublisher>(engine, config);
  });

  //------------------------------------------------------------------------------------------------------------------//
} // namespace muse2::comp
