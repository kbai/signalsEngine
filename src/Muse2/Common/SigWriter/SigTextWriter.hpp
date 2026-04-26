#pragma once

#include <Muse2/Common/Registry.hpp>
#include <Muse2/Common/Signal.hpp>
#include <Muse2/Common/XMLConfig.hpp>

#include <Muse2/Common/CGraph/Types.hpp>

#include <ostream>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  class SigTextWriterBase
  {
  public:
    SigTextWriterBase(const SigTextWriterBase&) = delete;
    SigTextWriterBase(SigTextWriterBase&&) = delete;

    bool operator=(const SigTextWriterBase&) = delete;
    bool operator=(SigTextWriterBase&&) = delete;

    std::ostream& getStream() { return *m_streamPtr; }

  protected:
    SigTextWriterBase(const tinyxml2::XMLElement& config, Clock::Duration outputTimeShift, const FormatMap& formatMap);
    ~SigTextWriterBase();

    void write(const SigName& sigName, const Symbol& symbol, const Venue& venue, const SigHeader& sig);
    void write(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName, const Symbol& symbol,
        const Venue& venue, const SigHeader& sig);
    void writeBad(const SigName& sigName, const Symbol& symbol, const Venue& venue, NanoTimestamp time);
    void writeBad(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName, const Symbol& symbol,
        const Venue& venue, NanoTimestamp time);

  private:
    enum class Theme
    {
      PLAIN,
      MUSE
    };

    struct ThemeConfig
    {
      static constexpr std::size_t COLOR_CODE_LEN = 5;

      void setMuseTheme();

      char sigColor[COLOR_CODE_LEN + 1] = {};
      char symbolColor[COLOR_CODE_LEN + 1] = {};
      char timeColor[COLOR_CODE_LEN + 1] = {};
      char badColor[COLOR_CODE_LEN + 1] = {};
      char reset[COLOR_CODE_LEN + 1] = {};
    };

    Registry& m_registry;
    std::ostream* m_streamPtr = nullptr;
    bool m_isFstream;
    bool m_printDate;
    Clock::Duration m_outputTimeShift;
    uint32_t m_subsecondDigits;
    uint32_t m_pennyDigits;
    ThemeConfig m_themeConfig;
    std::filesystem::path m_filePath;

    Theme parseConfig(const tinyxml2::XMLElement& config, const FormatMap& formatMap);
    void prepareFileStream(const tinyxml2::XMLElement& config);
    void prepareStdoutStream(Theme theme);
    void setTheme();
  };

  //------------------------------------------------------------------------------------------------------------------//

  class SigTextWriter : public SigTextWriterBase
  {
  public:
    SigTextWriter(const tinyxml2::XMLElement& config, Clock::Duration outputTimeShift, const FormatMap& formatMap)
      : SigTextWriterBase(config, outputTimeShift, formatMap)
    {}
    SigTextWriter(const SigTextWriter&) = delete;
    SigTextWriter(SigTextWriter&&) = delete;
    ~SigTextWriter() = default;

    SigTextWriter& operator=(const SigTextWriter&) = delete;
    SigTextWriter& operator=(SigTextWriter&&) = delete;

    void write(const SigName& sigName, const Symbol& symbol, const Venue& venue, const SigHeader& sig)
    {
      return SigTextWriterBase::write(sigName, symbol, venue, sig);
    }

    void writeBad(const SigName& sigName, const Symbol& symbol, const Venue& venue, NanoTimestamp time)
    {
      return SigTextWriterBase::writeBad(sigName, symbol, venue, time);
    }
  };

  //------------------------------------------------------------------------------------------------------------------//

  class CGSigTextWriter : public SigTextWriterBase
  {
  public:
    CGSigTextWriter(const tinyxml2::XMLElement& config, Clock::Duration outputTimeShift, const FormatMap& formatMap)
      : SigTextWriterBase(config, outputTimeShift, formatMap)
    {}
    CGSigTextWriter(const CGSigTextWriter&) = delete;
    CGSigTextWriter(CGSigTextWriter&&) = delete;
    ~CGSigTextWriter() = default;

    CGSigTextWriter& operator=(const CGSigTextWriter&) = delete;
    CGSigTextWriter& operato(CGSigTextWriter&&) = delete;

    void write(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName, const Symbol& symbol,
        const Venue& venue, const SigHeader& sig)
    {
      return SigTextWriterBase::write(group, evalSeq, sigName, symbol, venue, sig);
    }

    void writeBad(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName, const Symbol& symbol,
        const Venue& venue, NanoTimestamp time)
    {
      return SigTextWriterBase::writeBad(group, evalSeq, sigName, symbol, venue, time);
    }
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2