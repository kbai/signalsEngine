#include "SigTextWriter.hpp"

#include <Muse2/Common/MarketDataIO.hpp>

#include <fstream>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  SigTextWriterBase::SigTextWriterBase(
      const tinyxml2::XMLElement& config, Clock::Duration outputTimeShift, const FormatMap& formatMap)
    : m_registry(getRegistry()), m_outputTimeShift(outputTimeShift)
  {
    auto theme = parseConfig(config, formatMap);

    if (m_filePath.empty())
      prepareStdoutStream(theme);
    else
      prepareFileStream(config);
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigTextWriterBase::~SigTextWriterBase()
  {
    if (m_isFstream)
    {
      dynamic_cast<std::ofstream*>(m_streamPtr)->close();
      delete m_streamPtr;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigTextWriterBase::Theme SigTextWriterBase::parseConfig(
      const tinyxml2::XMLElement& config, const FormatMap& formatMap)
  {
    constexpr auto ATTR_FILE = "File";
    constexpr auto ATTR_PRINT_DATE = "PrintDate";
    constexpr auto ATTR_SUBSECOND_DIGITS = "SubSecondDigits";
    constexpr auto ATTR_PENNY_DIGITS = "PennyDigits";
    constexpr auto ATTR_THEME = "Theme";

    // Open file is specified
    bool hasFileName
        = XMLConfig::parseFormatAttribute(config, ATTR_FILE, m_filePath, std::filesystem::path(), formatMap);
    XMLConfig::parseAttribute(config, ATTR_PRINT_DATE, m_printDate, false);
    XMLConfig::parseAttribute(config, ATTR_SUBSECOND_DIGITS, m_subsecondDigits, uint32_t(6));
    XMLConfig::parseAttribute(config, ATTR_PENNY_DIGITS, m_pennyDigits, uint32_t(4));

    if (hasFileName && m_filePath.empty())
      THROW_CONFIG_EX_XML("Path must not be empty.", config);

    Theme theme;

    XMLConfig::parseEnumAttribute(
        config, ATTR_THEME, {{Theme::PLAIN, "plain"}, {Theme::MUSE, "muse"}}, theme, Theme::MUSE);

    return theme;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigTextWriterBase::prepareFileStream(const tinyxml2::XMLElement& config)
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

  void SigTextWriterBase::prepareStdoutStream(Theme theme)
  {
    m_streamPtr = &std::cout;
    m_isFstream = false;

    if (::isatty(::fileno(::stdout)) && theme == Theme::MUSE)
      m_themeConfig.setMuseTheme();
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigTextWriterBase::write(const SigName& sigName, const Symbol& symbol, const Venue& venue, const SigHeader& sig)
  {
    auto sigTypeInfoPtr = m_registry.getSigTypeInfo(sig.typeId);

    if (!m_isFstream)
      (*m_streamPtr) << TimeShift(m_outputTimeShift) << PrintDate(m_printDate) << SubSecondDigits(m_subsecondDigits)
                     << PennyDigits(m_pennyDigits);

    (*m_streamPtr) << '[' << m_themeConfig.sigColor << sigName << m_themeConfig.reset;

    (*m_streamPtr) << ":" << m_themeConfig.symbolColor << symbol;

    if (venue)
      (*m_streamPtr) << SYMBOL_VENUE_SEPARATOR << venue;

    (*m_streamPtr) << " " << m_themeConfig.timeColor << sig.time << m_themeConfig.reset << "] ";

    if (_likely(sigTypeInfoPtr && sigTypeInfoPtr->prettyPrinter))
      sigTypeInfoPtr->prettyPrinter(*m_streamPtr, sig);
    else
      (*m_streamPtr) << "<no printer found>";

    (*m_streamPtr) << std::endl;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigTextWriterBase::write(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName,
      const Symbol& symbol, const Venue& venue, const SigHeader& sig)
  {
    (*m_streamPtr) << group.get() << '/' << evalSeq << ' ';
    write(sigName, symbol, venue, sig);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigTextWriterBase::writeBad(const SigName& sigName, const Symbol& symbol, const Venue& venue, NanoTimestamp time)
  {
    if (!m_isFstream)
      (*m_streamPtr) << TimeShift(m_outputTimeShift) << PrintDate(m_printDate);

    (*m_streamPtr) << '[' << m_themeConfig.sigColor << sigName << m_themeConfig.reset;

    (*m_streamPtr) << ':' << m_themeConfig.symbolColor << symbol;

    if (venue)
      (*m_streamPtr) << SYMBOL_VENUE_SEPARATOR << venue;

    (*m_streamPtr) << " " << m_themeConfig.timeColor << time << m_themeConfig.reset;

    (*m_streamPtr) << "] " << m_themeConfig.badColor << "<bad signal>" << m_themeConfig.reset << std::endl;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigTextWriterBase::writeBad(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName,
      const Symbol& symbol, const Venue& venue, NanoTimestamp time)
  {
    (*m_streamPtr) << group.get() << '/' << evalSeq << ' ';
    writeBad(sigName, symbol, venue, time);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigTextWriterBase::ThemeConfig::setMuseTheme()
  {
    std::strncpy(sigColor, "\033[92m", COLOR_CODE_LEN + 1);
    std::strncpy(symbolColor, "\033[94m", COLOR_CODE_LEN + 1);
    std::strncpy(timeColor, "\033[96m", COLOR_CODE_LEN + 1);
    std::strncpy(badColor, "\033[91m", COLOR_CODE_LEN + 1);
    std::strncpy(reset, "\033[0m", COLOR_CODE_LEN + 1);
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
