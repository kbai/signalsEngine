#include "SigCSVWriter.hpp"

#include <Muse2/Common/Engine.hpp>
#include <Muse2/Common/MarketDataIO.hpp>

#include <fstream>

namespace muse2
{
  namespace
  {
    //----------------------------------------------------------------------------------------------------------------//

    struct SigTypeDims
    {
      SigTypeDims(const SigType& sigType, SigDims sigDims) : sigType(sigType), sigDims(std::move(sigDims)) {}

      bool operator<(const SigTypeDims& o) const
      {
        if (sigType < o.sigType)
          return true;
        else if (o.sigType < sigType)
          return false;
        else
          return sigDims < o.sigDims;
      }

      SigType sigType;
      SigDims sigDims;
    };

    //----------------------------------------------------------------------------------------------------------------//
  } // end namespace

  //------------------------------------------------------------------------------------------------------------------//

  SigCSVWriterBase::SigCSVWriterBase(
      Clock::Duration outputTimeShift, const tinyxml2::XMLElement& config, const FormatMap& formatMap)
    : m_registry(getRegistry()), m_outputTimeShift(outputTimeShift)
  {
    m_filePath = parseConfig(config, formatMap);

    if (m_filePath.empty())
      prepareStdoutStream();
    else
      prepareFileStream(config);
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigCSVWriterBase::~SigCSVWriterBase()
  {
    if (m_isFstream)
    {
      dynamic_cast<std::ofstream*>(m_streamPtr)->close();
      delete m_streamPtr;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::filesystem::path SigCSVWriterBase::parseConfig(const tinyxml2::XMLElement& config, const FormatMap& formatMap)
  {
    constexpr auto ATTR_FILE = "File";
    constexpr auto ATTR_PRINT_DATE = "PrintDate";
    constexpr auto ATTR_SUBSECOND_DIGITS = "SubSecondDigits";
    constexpr auto ATTR_PENNY_DIGITS = "PennyDigits";

    // Open file is specified
    std::filesystem::path fileName;

    bool hasFileName = XMLConfig::parseFormatAttribute(config, ATTR_FILE, fileName, std::filesystem::path(), formatMap);
    XMLConfig::parseAttribute(config, ATTR_PRINT_DATE, m_printDate, false);
    XMLConfig::parseAttribute(config, ATTR_SUBSECOND_DIGITS, m_subsecondDigits, uint32_t(3));
    XMLConfig::parseAttribute(config, ATTR_PENNY_DIGITS, m_pennyDigits, uint32_t(4));

    if (hasFileName && fileName.empty())
      THROW_CONFIG_EX_XML("Path must not be empty.", config);

    return fileName;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigCSVWriterBase::prepareFileStream(const tinyxml2::XMLElement& config)
  {
    auto parentPath = m_filePath.parent_path();
    if (!parentPath.empty())
    {
      std::error_code errorCode;
      std::filesystem::create_directories(parentPath, errorCode);
      if (errorCode)
        THROW_CONFIG_EX_XML(
            STACK_MSG("Could not create directory '" << parentPath.string() << "'.", errorCode.message()), config);
    }
    m_streamPtr = new std::ofstream(m_filePath, std::ios::out | std::ios::trunc | std::ios::binary);
    if (!*m_streamPtr)
      THROW_CONFIG_EX_XML("Could not open file '" << m_filePath.string() << "' for writing.", config);
    m_isFstream = true;

    (*m_streamPtr) << TimeShift(m_outputTimeShift) << PrintDate(m_printDate) << SubSecondDigits(m_subsecondDigits)
                   << PennyDigits(m_pennyDigits);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigCSVWriterBase::prepareStdoutStream()
  {
    m_streamPtr = &std::cout;
    m_isFstream = false;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigCSVWriterBase::writeHeader(Engine& engine, const std::vector<SigName>& sigNames, bool printEvalSeq)
  {
    std::set<SigName> processedNames;
    std::vector<const SigInfo*> sigInfos;
    sigInfos.reserve(sigNames.size());

    for (auto& sigName : sigNames)
    {
      if (processedNames.insert(sigName).second)
      {
        auto sigInfoPtr = engine.getSigInfo(sigName);

        if (sigInfoPtr)
          sigInfos.emplace_back(sigInfoPtr);
      }
    }

    writeHeader(sigInfos, printEvalSeq);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigCSVWriterBase::writeHeader(const std::vector<const SigInfo*>& sigInfos, bool printEvalSeq)
  {
    std::map<std::tuple<SigType, SigSize>, std::set<SigName>> sigSegment;

    for (auto sigInfo : sigInfos)
    {
      sigSegment[{sigInfo->sigTypeInfo->sigType, sigInfo->maxSigSize}].insert(
          sigInfo->sigName);
    }

    for (auto& [sigProp, sigNameSet] : sigSegment)
    {
      (*m_streamPtr) << "# Type: " << std::get<SigType>(sigProp) << '\n';

      (*m_streamPtr) << "#   Signals: ";

      std::size_t i = 0;
      std::stringstream ss;

      for (auto& sigName : sigNameSet)
      {
        if (i != 0 && i % 10 == 0)
          (*m_streamPtr) << "\n#            ";

        (*m_streamPtr) << sigName;

        if (i != sigNameSet.size() - 1)
          (*m_streamPtr) << ',';

        ++i;
      }

      (*m_streamPtr) << "\n#   Columns: ";

      if (printEvalSeq)
        (*m_streamPtr) << "CG Parallel Group, CG Eval Cycle, ";

      (*m_streamPtr) << "Signal,Symbol,Time";

      auto sigTypeInfoPtr = m_registry.getSigTypeInfo(std::get<SigType>(sigProp));
      if (sigTypeInfoPtr)
      {
        for (auto& header : sigTypeInfoPtr->csvHeaders)
          (*m_streamPtr) << ',' << header;
      }

      (*m_streamPtr) << '\n';
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigCSVWriterBase::write(const SigName& sigName, const Symbol& symbol, const Venue& venue, const SigHeader& sig)
  {
    auto sigTypeInfoPtr = m_registry.getSigTypeInfo(sig.typeId);

    if (!m_isFstream)
      (*m_streamPtr) << TimeShift(m_outputTimeShift) << PrintDate(m_printDate) << SubSecondDigits(m_subsecondDigits)
                     << PennyDigits(m_pennyDigits);

    (*m_streamPtr) << sigName << ',' << symbol;

    if (venue)
      (*m_streamPtr) << SYMBOL_VENUE_SEPARATOR << venue;

    (*m_streamPtr) << ',' << sig.time << ',';

    if (sigTypeInfoPtr && sigTypeInfoPtr->csvPrinter)
      sigTypeInfoPtr->csvPrinter(*m_streamPtr, sig);
    else
      (*m_streamPtr) << "<no printer found>";

    (*m_streamPtr) << std::endl;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigCSVWriterBase::write(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName,
      const Symbol& symbol, const Venue& venue, const SigHeader& sig)
  {
    (*m_streamPtr) << group.get() << ',' << evalSeq << ',';
    write(sigName, symbol, venue, sig);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigCSVWriterBase::writeBad(const SigName& sigName, const Symbol& symbol, const Venue& venue, NanoTimestamp time)
  {
    if (!m_isFstream)
      (*m_streamPtr) << TimeShift(m_outputTimeShift);

    (*m_streamPtr) << sigName << ',' << symbol;

    if (venue)
      (*m_streamPtr) << SYMBOL_VENUE_SEPARATOR << venue;

    (*m_streamPtr) << ',' << time << ",<bad signal>";
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigCSVWriterBase::writeBad(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName,
      const Symbol& symbol, const Venue& venue, NanoTimestamp time)
  {
    (*m_streamPtr) << group.get() << ',' << evalSeq << ',';
    writeBad(sigName, symbol, venue, time);
  }

  //------------------------------------------------------------------------------------------------------------------//
