#pragma once

#include <Muse2/Common/Registry.hpp>
#include <Muse2/Common/Signal.hpp>
#include <Muse2/Common/XMLConfig.hpp>

#include <Muse2/Common/CGraph/Types.hpp>

#include <ostream>

namespace muse2
{
  struct SigInfo;

  //------------------------------------------------------------------------------------------------------------------//

  class SigCSVWriterBase
  {
  public:
    SigCSVWriterBase(const SigCSVWriterBase&) = delete;
    SigCSVWriterBase(SigCSVWriterBase&&) = delete;

    SigCSVWriterBase& operator=(const SigCSVWriterBase&) = delete;
    SigCSVWriterBase& operator=(SigCSVWriterBase&&) = delete;

    std::ostream& getStream() { return *m_streamPtr; }

    const std::filesystem::path& getFilePath() const { return m_filePath; }

  protected:
    SigCSVWriterBase(Clock::Duration outputTimeShift, const tinyxml2::XMLElement& config, const FormatMap& formatMap);
    ~SigCSVWriterBase();

    void writeHeader(const std::vector<const SigInfo*>& sigInfos, bool printEvalSeq);
    void writeHeader(Engine& engine, const std::vector<SigName>& sigNames, bool printEvalSeq);

    void write(const SigName& sigName, const Symbol& symbol, const Venue& venue, const SigHeader& sig);
    void write(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName, const Symbol& symbol,
        const Venue& venue, const SigHeader& sig);

    void writeBad(const SigName& sigName, const Symbol& symbol, const Venue& venue, NanoTimestamp time);
    void writeBad(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName, const Symbol& symbol,
        const Venue& venue, NanoTimestamp time);

  private:
    Registry& m_registry;
    std::ostream* m_streamPtr = nullptr;
    bool m_isFstream;
    bool m_printDate;
    Clock::Duration m_outputTimeShift;
    uint32_t m_subsecondDigits;
    uint32_t m_pennyDigits;
    std::filesystem::path m_filePath;

    std::filesystem::path parseConfig(const tinyxml2::XMLElement& config, const FormatMap& formatMap);
    void prepareFileStream(const tinyxml2::XMLElement& config);
    void prepareStdoutStream();
  };

  //------------------------------------------------------------------------------------------------------------------//

  class SigCSVWriter : public SigCSVWriterBase
  {
  public:
    SigCSVWriter(Clock::Duration outputTimeShift, const tinyxml2::XMLElement& config, const FormatMap& formatMap)
      : SigCSVWriterBase(outputTimeShift, config, formatMap)
    {}

    void writeHeader(const std::vector<const SigInfo*>& sigInfos) { SigCSVWriterBase::writeHeader(sigInfos, false); }
    void writeHeader(Engine& engine, const std::vector<SigName>& sigNames)
    {
      SigCSVWriterBase::writeHeader(engine, sigNames, false);
    }

    void write(const SigName& sigName, const Symbol& symbol, const Venue& venue, const SigHeader& sig)
    {
      SigCSVWriterBase::write(sigName, symbol, venue, sig);
    }

    void writeBad(const SigName& sigName, const Symbol& symbol, const Venue& venue, NanoTimestamp time)
    {
      SigCSVWriterBase::writeBad(sigName, symbol, venue, time);
    }
  };

  //------------------------------------------------------------------------------------------------------------------//

  class CGSigCSVWriter : public SigCSVWriterBase
  {
  public:
    CGSigCSVWriter(Clock::Duration outputTimeShift, const tinyxml2::XMLElement& config, const FormatMap& formatMap)
      : SigCSVWriterBase(outputTimeShift, config, formatMap)
    {}

    void writeHeader(const std::vector<const SigInfo*>& sigInfos) { SigCSVWriterBase::writeHeader(sigInfos, true); }
    void writeHeader(Engine& engine, const std::vector<SigName> sigNames)
    {
      SigCSVWriterBase::writeHeader(engine, sigNames, true);
    }

    void write(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName, const Symbol& symbol,
        const Venue& venue, const SigHeader& sig)
    {
      SigCSVWriterBase::write(group, evalSeq, sigName, symbol, venue, sig);
    }

    void writeBad(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName, const Symbol& symbol,
        const Venue& venue, NanoTimestamp time)
    {
      SigCSVWriterBase::writeBad(group, evalSeq, sigName, symbol, venue, time);
    }
  };

  //------------------------------------------------------------------------------------------------------------------//
}// end namespace muse2