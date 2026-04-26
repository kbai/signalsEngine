#pragma once

#include "SigFileMagic.hpp"

#include <Muse2/Common/Engine.hpp>
#include <Muse2/Common/Registry.hpp>
#include <Muse2/Common/Signal.hpp>
#include <Muse2/Common/XMLConfig.hpp>

#include <Muse2/Common/CGraph/Types.hpp>

#include <fstream>
#include <tuple>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  class SigFileWriterBase
  {
  public:
    SigFileWriterBase(const SigFileWriterBase&) = delete;
    SigFileWriterBase(SigFileWriterBase&& o) = delete;

    SigFileWriterBase& operator=(const SigFileWriterBase&) = delete;
    SigFileWriterBase& operator=(SigFileWriterBase&& o) = delete;

    std::ostream& getStream() { return m_fileStream; }
    void writeSymbolTable();

    bool isOpen() const;

    const std::filesystem::path& getFilePath() const { return m_filePath; }

  protected:
    SigFileWriterBase(const SymbolTable& symbolTable, std::filesystem::path filePath, bool overwriteFile);
    SigFileWriterBase(const SymbolTable& symbolTable, const tinyxml2::XMLElement& config, const FormatMap& formatMap);
    ~SigFileWriterBase() = default;

    void open(SigFileMagic magic, const Symbology& symbology, std::vector<SigSpec> sigSpecs);
    void open(SigFileMagic magic, Engine& engine, const std::vector<SigName>& sigNames);

    void write(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SigHeader& sig);
    void write(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName, SymbolVenueIndex symbolVenueIndex,
        const SigHeader& sig);

    void writeBad(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, NanoTimestamp time);
    void writeBad(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName,
        SymbolVenueIndex symbolVenueIndex, NanoTimestamp time);

  private:
    static constexpr std::size_t SYMBOL_TABLE_OFFSET = sizeof(SigFileMagic) + sizeof(Symbology);

    const tinyxml2::XMLElement* m_configPtr = nullptr;
    const SymbolTable& m_symbolTable;
    std::filesystem::path m_filePath;
    std::unordered_map<SigName, std::tuple<uint32_t, SigTypeID, SigSize>> m_sigDict;
    std::ofstream m_fileStream;

    void checkFileDoesNotExist() const;
    void writeSigTypeDictionary(const std::vector<const SigTypeInfo*>& sigTypes);
    void writeSigDictionary(const std::vector<SigSpec>& sigSpecs, const std::vector<const SigTypeInfo*>& sigTypes);
  };

  //------------------------------------------------------------------------------------------------------------------//

  class SigFileWriter : public SigFileWriterBase
  {
  public:
    SigFileWriter(const SymbolTable& symbolTable, const std::filesystem::path& filePath, bool overwriteFile = false)
      : SigFileWriterBase(symbolTable, filePath, overwriteFile)
    {}
    SigFileWriter(const SymbolTable& symbolTable, const tinyxml2::XMLElement& config, const FormatMap& formatMap)
      : SigFileWriterBase(symbolTable, config, formatMap)
    {}

    SigFileWriter(const SigFileWriter&) = delete;
    SigFileWriter(SigFileWriter&&) = delete;

    ~SigFileWriter() = default;

    SigFileWriter& operator=(const SigFileWriter&) = delete;
    SigFileWriter& operator=(SigFileWriter&&) = delete;

    void open(const Symbology& symbology, const std::vector<SigSpec>& sigSpecs)
    {
      SigFileWriterBase::open(SIG_FILE_MAGIC, symbology, sigSpecs);
    }

    void open(Engine& engine, const std::vector<SigName>& sigNames)
    {
      SigFileWriterBase::open(SIG_FILE_MAGIC, engine, sigNames);
    }

    void write(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SigHeader& sig)
    {
      SigFileWriterBase::write(sigName, symbolVenueIndex, sig);
    }

    template <typename TSig>
    void write(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const TSig& sig)
    {
      static_assert(IsSignal_v<TSig>);
      write(sigName, symbolVenueIndex, sig.h);
    }

    void writeBad(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, NanoTimestamp time)
    {
      SigFileWriterBase::writeBad(sigName, symbolVenueIndex, time);
    }
  };

  //------------------------------------------------------------------------------------------------------------------//

  class CGSigFileWriter : public SigFileWriterBase
  {
  public:
    CGSigFileWriter(const SymbolTable& symbolTable, const std::filesystem::path& filePath, bool overwriteFile = false)
      : SigFileWriterBase(symbolTable, filePath, overwriteFile)
    {}
    CGSigFileWriter(const SymbolTable& symbolTable, const tinyxml2::XMLElement& config, const FormatMap& formatMap)
      : SigFileWriterBase(symbolTable, config, formatMap)
    {}
    CGSigFileWriter(const CGSigFileWriter&) = delete;
    CGSigFileWriter(CGSigFileWriter&&) = delete;
    ~CGSigFileWriter() = default;

    CGSigFileWriter& operator=(const CGSigFileWriter&) = delete;
    CGSigFileWriter& operator=(CGSigFileWriter&&) = delete;

    void open(const Symbology& symbology, const std::vector<SigSpec>& sigSpecs)
    {
      SigFileWriterBase::open(CG_SIG_FILE_MAGIC, symbology, sigSpecs);
    }

    void open(Engine& engine, const std::vector<SigName>& sigNames)
    {
      SigFileWriterBase::open(CG_SIG_FILE_MAGIC, engine, sigNames);
    }

    void write(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName, SymbolVenueIndex symbolVenueIndex,
        const SigHeader& sig)
    {
      SigFileWriterBase::write(group, evalSeq, sigName, symbolVenueIndex, sig);
    }

    template <typename TSig>
    void write(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName, SymbolVenueIndex symbolVenueIndex,
        const TSig& sig)
    {
      static_assert(IsSignal_v<TSig>);
      write(group, evalSeq, sigName, symbolVenueIndex, sig.h);
    }

    void writeBad(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName,
        SymbolVenueIndex symbolVenueIndex, NanoTimestamp time)
    {
      SigFileWriterBase::writeBad(group, evalSeq, sigName, symbolVenueIndex, time);
    }
  };

  //------------------------------------------------------------------------------------------------------------------//
