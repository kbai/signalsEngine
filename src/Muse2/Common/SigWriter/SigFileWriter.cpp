#include "SigFileWriter.hpp"

#include <Muse2/Common/Engine.hpp>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  SigFileWriterBase::SigFileWriterBase(
      const SymbolTable& symbolTable, std::filesystem::path filePath, bool overwriteFile)
    : m_symbolTable(symbolTable), m_filePath(std::move(filePath))
  {
    if (overwriteFile == false)
      checkFileDoesNotExist();
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigFileWriterBase::SigFileWriterBase(
      const SymbolTable& symbolTable, const tinyxml2::XMLElement& config, const FormatMap& formatMap)
    : m_configPtr(&config), m_symbolTable(symbolTable)
  {
    constexpr auto ATTR_FILE = "File";
    constexpr auto ATTR_OVERWRITE_FILE = "OverwriteFile";

    bool overwriteFile;

    XMLConfig::parseFormatAttribute(config, ATTR_FILE, m_filePath, formatMap);
    XMLConfig::parseAttribute(config, ATTR_OVERWRITE_FILE, overwriteFile, false);

    if (overwriteFile == false)
      checkFileDoesNotExist();
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigFileWriterBase::checkFileDoesNotExist() const
  {
    if (std::filesystem::exists(m_filePath))
      THROW_CONFIG_EX_XML("File " << m_filePath << " already exists.", m_configPtr);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigFileWriterBase::open(SigFileMagic magic, const Symbology& symbology, std::vector<SigSpec> sigSpecs)
  {
    assert(m_fileStream.is_open() == false);

    auto parentPath = m_filePath.parent_path();
    if (!parentPath.empty())
    {
      std::error_code errorCode;
      std::filesystem::create_directories(parentPath, errorCode);
      if (errorCode)
        THROW_CONFIG_EX_XML(
            STACK_MSG("Could not create directory '" << parentPath.string() << "'.", errorCode.message()), m_configPtr);
    }

    m_fileStream.open(m_filePath, std::ios::out | std::ios::trunc | std::ios::binary);

    if (!m_fileStream)
      THROW_CONFIG_EX_XML("Could not open file '" << m_filePath.string() << "' for writing.", m_configPtr);

    // Magic
    m_fileStream.write(reinterpret_cast<const char*>(&magic), sizeof(magic)); // NOLINT

    // Symbology
    m_fileStream.write(reinterpret_cast<const char*>(&symbology), sizeof(symbology)); // NOLINT

    // Write symbol table
    assert(m_fileStream.tellp() == SYMBOL_TABLE_OFFSET);
    writeSymbolTable();

    const auto sigTypeInfos = resolveMaxSigSizes(sigSpecs);

    // Signal type dictionary
    writeSigTypeDictionary(sigTypeInfos);

    // Signal dictionary
    writeSigDictionary(sigSpecs, sigTypeInfos);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigFileWriterBase::writeSigTypeDictionary(const std::vector<const SigTypeInfo*>& sigTypes)
  {
    const uint32_t sigTypeCount = sigTypes.size();
    m_fileStream.write(reinterpret_cast<const char*>(&sigTypeCount), sizeof(sigTypeCount)); // NOLINT

    for (uint32_t i = 0; i < sigTypeCount; ++i)
    {
      const auto& sigTypeInfo = *sigTypes[i];
      m_fileStream.write(reinterpret_cast<const char*>(&sigTypeInfo.sigType), sizeof(SigType));       // NOLINT
      m_fileStream.write(reinterpret_cast<const char*>(&sigTypeInfo.sigVersion), sizeof(SigVersion)); // NOLINT
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigFileWriterBase::writeSigDictionary(
      const std::vector<SigSpec>& sigSpecs, const std::vector<const SigTypeInfo*>& sigTypes)
  {
    uint32_t sigCount = sigSpecs.size();
    m_fileStream.write(reinterpret_cast<const char*>(&sigCount), sizeof(sigCount)); // NOLINT

    for (uint32_t sigNameId = 0; sigNameId < sigCount; ++sigNameId)
    {
      const auto& sigSpec = sigSpecs[sigNameId];

      // Write Signal Name
      // NOLINTNEXTLINE
      m_fileStream.write(reinterpret_cast<const char*>(&sigSpec.sigName), sizeof(sigSpec.sigName));

      // Write Signal Type Index
      uint32_t sigTypeIndex = 0;
      while (sigTypes[sigTypeIndex]->sigType != sigSpec.sigType && sigTypeIndex < sigTypes.size())
        ++sigTypeIndex;

      if (sigTypeIndex == sigTypes.size())
      {
        assert(0);
        THROW_EX(RuntimeException, "assert");
      }

      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      m_fileStream.write(reinterpret_cast<const char*>(&sigTypeIndex), sizeof(sigTypeIndex));

      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      m_fileStream.write(reinterpret_cast<const char*>(&sigSpec.maxSigSize), sizeof(sigSpec.maxSigSize));

      if (m_sigDict.try_emplace(sigSpec.sigName, sigNameId, sigTypes[sigTypeIndex]->sigTypeId, sigSpec.maxSigSize)
              .second
          == false)
        THROW_EX(RuntimeException, "Duplicate signal name.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigFileWriterBase::open(uint64_t magic, Engine& engine, const std::vector<SigName>& sigNames)
  {
    std::set<SigName> processedNames;
    std::vector<SigSpec> sigSpecs;
    sigSpecs.reserve(sigNames.size());

    for (auto& sigName : sigNames)
    {
      if (processedNames.insert(sigName).second)
      {
        auto sigInfoPtr = engine.getSigInfo(sigName);

        if (sigInfoPtr)
          sigSpecs.push_back({sigName, sigInfoPtr->sigTypeInfo->sigType, sigInfoPtr->maxSigSize});
      }
    }

    open(magic, engine.getSystemSymbology(), sigSpecs);
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool SigFileWriterBase::isOpen() const { return m_fileStream.is_open(); }

  //------------------------------------------------------------------------------------------------------------------//

  void SigFileWriterBase::writeSymbolTable()
  {
    assert(m_fileStream.is_open() == true);

    m_fileStream.seekp(SYMBOL_TABLE_OFFSET, std::ios_base::beg);

    uint32_t symbolCapacity = m_symbolTable.getSymbolCapacity();
    uint32_t venueCapacity = m_symbolTable.getVenueCapacity();
    uint32_t symbolCount = m_symbolTable.getSymbolCount();
    uint32_t venueCount = m_symbolTable.getVenueCount();

    // Write capacities and counts
    m_fileStream.write(reinterpret_cast<const char*>(&symbolCapacity), sizeof(symbolCapacity)); // NOLINT
    m_fileStream.write(reinterpret_cast<const char*>(&symbolCount), sizeof(symbolCount));       // NOLINT

    m_fileStream.write(reinterpret_cast<const char*>(&venueCapacity), sizeof(venueCapacity)); // NOLINT
    m_fileStream.write(reinterpret_cast<const char*>(&venueCount), sizeof(venueCount));       // NOLINT

    // Write symbol table
    for (SymbolIndex symbolIndex = 0; symbolIndex < symbolCount; ++symbolIndex)
    {
      auto& symbol = m_symbolTable.getSymbol(symbolIndex);
      m_fileStream.write(reinterpret_cast<const char*>(&symbol), sizeof(symbol)); // NOLINT
    }

    if (symbolCapacity > symbolCount)
      m_fileStream.seekp((symbolCapacity - symbolCount) * sizeof(Symbol), std::ios_base::cur);

    // Write venue table
    for (VenueIndex venueIndex = 0; venueIndex < venueCount; ++venueIndex)
    {
      auto& venue = m_symbolTable.getVenue(venueIndex);
      m_fileStream.write(reinterpret_cast<const char*>(&venue), sizeof(venue)); // NOLINT
    }

    if (venueCapacity > venueCount)
      m_fileStream.seekp((venueCapacity - venueCount) * sizeof(Venue), std::ios_base::cur);

    // Position cursor at the end of file
    auto curPos = m_fileStream.tellp();

    m_fileStream.seekp(0, std::ios_base::end);
    if (curPos > m_fileStream.tellp())
      m_fileStream.seekp(curPos, std::ios_base::beg);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigFileWriterBase::write(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SigHeader& sig)
  {
    assert(m_fileStream.is_open());

    const auto itr = m_sigDict.find(sigName);

    if (_unlikely(itr == m_sigDict.end()))
      return;

    const auto& sigData = itr->second;
    if (_unlikely(sig.typeId != std::get<1>(sigData)))
      THROW_EX(RuntimeException, "Invalid signal type ID in the header.");

    if (_unlikely(sig.sigSize > std::get<2>(sigData)))
      THROW_EX(RuntimeException,
          "Signal size is greater than expected (expected: <=" << std::get<2>(sigData) << ", actual: " << sig.sigSize
                                                               << ").");

    // NOLINTNEXTLINE
    m_fileStream.write(reinterpret_cast<const char*>(&std::get<0>(sigData)), sizeof(uint32_t));
    // NOLINTNEXTLINE
    m_fileStream.write(reinterpret_cast<const char*>(&symbolVenueIndex), sizeof(symbolVenueIndex));
    // NOLINTNEXTLINE
    m_fileStream.write(reinterpret_cast<const char*>(&sig), sig.sigSize);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigFileWriterBase::writeBad(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, NanoTimestamp time)
  {
    assert(m_fileStream.is_open());

    auto itr = m_sigDict.find(sigName);

    if (_unlikely(itr == m_sigDict.end()))
      return;

    const auto& sigData = itr->second;

    // NOLINTNEXTLINE
    m_fileStream.write(reinterpret_cast<const char*>(&std::get<0>(sigData)), sizeof(uint32_t));
    // NOLINTNEXTLINE
    m_fileStream.write(reinterpret_cast<const char*>(&symbolVenueIndex), sizeof(symbolVenueIndex));

    SigHeader sig(SigHeaderOnly(), time);
    m_fileStream.write(reinterpret_cast<const char*>(&sig), sig.sigSize); // NOLINT
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigFileWriterBase::write(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName,
      SymbolVenueIndex symbolVenueIndex, const SigHeader& sig)
  {
    // NOLINTNEXTLINE
    m_fileStream.write(reinterpret_cast<const char*>(&group.get()), sizeof(group));
    // NOLINTNEXTLINE
    m_fileStream.write(reinterpret_cast<const char*>(&evalSeq), sizeof(evalSeq));
    write(sigName, symbolVenueIndex, sig);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigFileWriterBase::writeBad(cg::GroupPosition group, cg::EvalSeq evalSeq, const SigName& sigName,
      SymbolVenueIndex symbolVenueIndex, NanoTimestamp time)
  {
    // NOLINTNEXTLINE
    m_fileStream.write(reinterpret_cast<const char*>(&group.get()), sizeof(group));
    // NOLINTNEXTLINE
    m_fileStream.write(reinterpret_cast<const char*>(&evalSeq), sizeof(evalSeq));
    writeBad(sigName, symbolVenueIndex, time);
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
