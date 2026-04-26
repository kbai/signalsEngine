#include "SigFileReader.hpp"
#include "SigFileMagic.hpp"

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  SigFileReader::SigFileReader(SymbolTable& symbolTable, std::filesystem::path filePath)
    : m_logger(log4cxx::Logger::getLogger("SigFileReader")), m_symbolTable(symbolTable), m_filePath(std::move(filePath))
  {}

  //------------------------------------------------------------------------------------------------------------------//

  SigFileReader::SigFileReader(SymbolTable& symbolTable, const tinyxml2::XMLElement& config, const FormatMap& formatMap)
    : m_logger(log4cxx::Logger::getLogger("SigFileReader")), m_configPtr(&config), m_symbolTable(symbolTable)
  {
    constexpr auto ATTR_FILE = "File";

    XMLConfig::parseFormatAttribute(config, ATTR_FILE, m_filePath, formatMap);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigFileReader::open(
      const Symbology& targetSymbology, const SymConverterSource& symConverterSource, const SymbolFilter& symbolFilter)
  {
    assert(m_fileStuam.is_open() == false);

    try
    {
      m_fileStream.open(m_filePath, std::ios::in | std::ios::binary);
      if (!m_fileStream)
        THROW_CONFIG_EX("Could not open file " << m_filePath << " for reading");

      // Magic
      auto magic = SIG_FILE_MAGIC;
      m_fileStream.read(reinterpret_cast<char*>(&magic), sizeof(magic)); // NOLINT
      if (m_fileStream.gcount() != sizeof(magic))
        THROW_CONFIG_EX("Error reading header (magic number).");

      if (magic != SIG_FILE_MAGIC)
        THROW_CONFIG_EX("Not a signal file - magic number does not match.");

      // Symbology
      Symbology symbology;
      m_fileStream.read(symbology.str, sizeof(Symbology));
      if (m_fileStream.gcount() != sizeof(Symbology))
        THROW_CONFIG_EX("Error reading header (symbology).");

      auto& symConverter = symConverterSource.getSymConverter(symbology, targetSymbology);

      readSymbolTale(symConverter, symbolFilter);

      auto fileSigTypes = readSigTypeDictionary();

      readSignalDictionary(fileSigTypes);

      allocateReadBuffer();
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX_XML(ex, "Cannot open file '" << m_filePath.string() << "'.", m_configPtr);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigFileReader::readSymbolTable(const SymConverter& symConverter, const SymbolFilter& symbolFilter)
  {
    assert(m_fileStream.is_open() == true);

    uint32_t fileSymbolCount, fileVenueCount;

    m_fileStream.read(reinterpret_cast<char*>(&m_fileSymbolCapacity), sizeof(m_fileSymbolCapacity)); // NOLINT
    if (_unlikely(m_fileStream.gcount() != sizeof(m_fileSymbolCapacity)))
      THROW_CONFIG_EX("Error reading Symbol Table (symbol capacity).");

    m_fileStream.read(reinterpret_cast<char*>(&fileSymbolCount), sizeof(fileSymbolCount)); // NOLINT
    if (_unlikely(m_fileStuam.gcount() != sizeof(fileSymbolCount)))
      THROW_CONFIG_EX("Error reading Symbol Table (symbol count).");

    m_fileStream.read(reinterpret_cast<char*>(&m_fileVenueCapacity), sizeof(m_fileVenueCapacity)); // NOLINT
    if (_unlikely(m_fileStream.gcount() != sizeof(m_fileVenueCapacity)))
      THROW_CONFIG_EX("Error reading Symbol Table (venue capacity).");

    m_fileStream.read(reinterpret_cast<char*>(&fileVenueCount), sizeof(fileVenueCount)); // NOLINT
    if (_unlikely(m_fileStream.gcount() != sizeof(fileVenueCount)))
      THROW_CONFIG_EX("Error reading Symbol Table (venue count).");

    m_symbolIndexMap.reserve(fileSymbolCount);
    m_venueIndexMap.reserve(fileVenueCount);

    // Read symbols
    for (SymbolIndex fileSymbolIndex = 0; fileSymbolIndex < fileSymbolCount; ++fileSymbolIndex)
    {
      Symbol fileSymbol, symbol;
      m_fileStream.read(reinterpret_cast<char*>(&fileSymbol), sizeof(fileSymbol)); // NOLINT
      if (_unlikely(m_fileStream.gcount() != sizeof(fileSymbol)))
        THROW_CONFIG_EX("Error reading Symbol Table (symbol index " << fileSymbolIndex << ").");

      symConverter.convert(fileSymbol, symbol);

      auto symbolIndex
          = (symbolFilter.isAccepted(symbol)) ? m_symbolTable.getSymbolIndex(symbol) : SymbolIndex::UNDEFINED;

      m_symbolIndexMap.push_back(symbolIndex);
    }

    if (m_fileSymbolCapacity > fileSymbolCount)
      m_fileStream.seekg((m_fileSymbolCapacity - fileSymbolCount) * sizeof(Symbol), std::ios_base::cur);

    // Read venues
    for (VenueIndex fileVenueIndex = 0; fileVenueIndex < fileVenueCount; ++fileVenueIndex)
    {
      Venue venue;
      m_fileStream.read(reinterpret_cast<char*>(&venue), sizeof(venue)); // NOLINT
      if (_unlikely(m_fileStream.gcount() != sizeof(venue)))
        THROW_CONFIG_EX("Error reading Symbol Table (venue index " << fileVenueIndex << ").");

      m_venueIndexMap.push_back(m_symbolTable.getVenueIndex(venue));
    }

    if (m_fileVenueCapacity > fileVenueCount)
      m_fileStream.seekg((m_fileVenueCapacity - fileVenueCount) * sizeof(Venue), std::ios_base::cur);
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::vector<const SigTypeInfo*> SigFileReader::readSigTypeDictionary()
  {
    std::vector<const SigTypeInfo*> fileSigTypes;

    uint32_t sigTypeCount;

    m_fileStream.read(reinterpret_cast<char*>(&sigTypeCount), sizeof(sigTypeCount)); // NOLINT
    if (_unlikely(m_fileStream.gcount() != sizeof(sigTypeCount)))
      THROW_CONFIG_EX("Error reading Signal Type Dictionary (entry count).");

    fileSigTypes.reserve(sigTypeCount);

    for (uint32_t i = 0; i < sigTypeCount; ++i)
    {
      SigType sigType;
      SigVersion fileSigVersion;

      m_fileStream.read(reinterpret_cast<char*>(&sigType), sizeof(sigType)); // NOLINT
      if (_unlikely(m_fileStream.gcount() != sizeof(sigType)))
        THROW_CONFIG_EX("Error reading Signal Type Dictionary (signal type).");

      m_fileStream.read(reinterpret_cast<char*>(&fileSigVersion), sizeof(fileSigVersion)); // NOLINT
      if (_unlikely(m_fileStream.gcount() != sizeof(fileSigVersion)))
        THROW_CONFIG_EX("Error reading Signal Type Dictionary (signal version).");

      auto sigTypeInfoPtr = getRegistry().getSigTypeInfo(sigType);

      if (sigTypeInfoPtr == nullptr)
        THROW_CONFIG_EX("Unknown signal type '" << sigType << "'.");

      if (sigTypeInfoPtr->sigVersion > fileSigVersion)
        THROW_CONFIG_EX("File contains earlier version of signal type '"
            << sigType << "' (file version: " << fileSigVersion << ", expected version: " << sigTypeInfoPtr->sigVersion
            << " or higher).");
      fileSigTypes.emplace_back(sigTypeInfoPtr);
    }

    return fileSigTypes;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigFileReader::readSignalDictionary(const std::vector<const SigTypeInfo*>& fileSigTypes)
  {
    // Signal type count
    uint32_t sigCount;
    m_fileStream.read(reinterpret_cast<char*>(&sigCount), sizeof(sigCount)); // NOLINT
    if (m_fileStream.gcount() != sizeof(sigCount))
      THROW_CONFIG_EX("Error reading signal dictionary (entry count).");

    m_sigDict.reserve(sigCount);

    // Read out signal types
    for (uint32_t i = 0; i < sigCount; i++)
    {
      SigName sigName;
      m_fileStream.read(reinterpret_cast<char*>(&sigName), sizeof(sigName)); // NOLINT
      if (m_fileStream.gcount() != sizeof(sigName))
        THROW_CONFIG_EX("Error reading signal dictionary (signal name).");

      uint32_t fileSigTypeIndex;
      m_fileStream.read(reinterpret_cast<char*>(&fileSigTypeIndex), sizeof(fileSigTypeIndex)); // NOLINT
      if (m_fileStream.gcount() != sizeof(fileSigTypeIndex))
        THROW_CONFIG_EX("Error reading signal dictionary (signal type index).");

      SigSize maxSigSize;
      m_fileStream.read(reinterpret_cast<char*>(&maxSigSize), sizeof(maxSigSize)); // NOLINT
      if (m_fileStream.gcount() != sizeof(maxSigSize))
        THROW_CONFIG_EX("Error reading signal dictionary (max signal size).");

      if (fileSigTypeIndex >= fileSigTypes.size())
        THROW_CONFIG_EX("Invalid signal type index.");

      auto sigTypeInfoPtr = fileSigTypes[fileSigTypeIndex];

      m_sigDict.emplace_back(SigInfo{sigTypeInfoPtr, sigName, maxSigSize}, PubHandle<SigHeader>());
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigFileReader::allocateReadBuffer()
  {
    m_maxSigSize = 0;

    for (const auto& sigDictEntry : m_sigDict)
      m_maxSigSize = std::max(m_maxSigSize, std::get<SigInfo>(sigDictEntry).maxSigSize);

    m_sigBufferPtr = std::make_unique<std::byte[]>(m_maxSigSize);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void SigFileReader::registerSignals(Engine& engine, const Node* requestor)
  {
    assert(m_fileStream.is_open() == true);

    for (auto& sigDictEntry : m_sigDict)
    {
      auto& sigInfo = std::get<SigInfo>(sigDictEntry);
      auto& pubHandle = std::get<PubHandle<SigHeader>>(sigDictEntry);

      pubHandle = engine.registerSignal(requestor, sigInfo.sigTypeInfo->sigType, sigInfo.sigName, sigInfo.maxSigSize);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//
