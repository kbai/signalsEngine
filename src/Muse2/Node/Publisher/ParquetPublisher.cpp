#include "ParquetPublisher.hpp"

#include <Muse2/Common/Registry.hpp>

#include <Muse2/Util/RingBuffer.hpp>
#include <Muse2/Util/Sys.hpp>

namespace muse2
{
  ParquetPublisher::ParquetPublisher(Engine& engine, const tinyxml2::XMLElement& config) : NodeBase(engine, config)
  {
    constexpr auto ATTR_FILE_NAME = "File";
    constexpr auto ATTR_OVERWRITE_FILE = "OverwriteFile";
    constexpr auto ATTR_PARQUET_WRITE_BATCH_SIZE = "ParquetWriteBatchSize";
    constexpr auto ATTR_PARQUET_MAX_ROW_GROUP_SIZE = "ParquetMaxRowGroupSize"; // Maximum group size in bytes
    constexpr auto ATTR_PARQUET_COMPRESSION = "ParquetCompression";
    constexpr auto ATTR_EXPORT_SIGNAL_NAME = "ExportSignalName"; // Save name of the signal in parquet file
    constexpr auto ATTR_LOG_SUPPORTED_SIGNALS
        = "LogSupportedSignals"; // Output list of signals supporting of parquet publishing
    constexpr auto ATTR_ASYNC = "Async";
    constexpr bool DEFAULT_ASYNC = true;

    XMLConfig::parseAttribute(config, ATTR_ASYNC, m_async, DEFAULT_ASYNC);
    if (m_async)
    {
      constexpr auto ATTR_CPU = "CPU";
      constexpr auto ATTR_CAPACITY = "AsyncCapacity";
      constexpr uint32_t DEFAULT_CAPACITY = 64;

      uint32_t capacity;
      XMLConfig::parseAttribute(config, ATTR_CPU, m_cpu, -1);
      XMLConfig::parseAttribute(config, ATTR_CAPACITY, capacity, DEFAULT_CAPACITY);

      m_ringBuffer = RingBuffer(capacity);
    }

    m_inputSigSyms = parseSigSymList(false);

    uint64_t parquetWriteBatchSize;
    arrow::Compression::type parquetCompressionType;
    bool overwriteFile;

    XMLConfig::parseFormatAttribute(config, ATTR_FILE_NAME, m_parquetFile, m_engine.getFormatMap());
    XMLConfig::parseAttribute(config, ATTR_OVERWRITE_FILE, overwriteFile, false);
    XMLConfig::parseAttribute(config, ATTR_PARQUET_WRITE_BATCH_SIZE, parquetWriteBatchSize, uint64_t(16'348));
    XMLConfig::parseAttribute(
        config, ATTR_PARQUET_MAX_ROW_GROUP_SIZE, m_parquetMaxGroupRowSize, uint64_t(1024 * 1024 * 1024));
    XMLConfig::parseEnumAttribute(config, ATTR_PARQUET_COMPRESSION,
        // clang-format off
          {
            {arrow::Compression::UNCOMPRESSED , "none"},
            {arrow::Compression::BROTLI, "brotli"},
            {arrow::Compression::GZIP, "gzip"},
            {arrow::Compression::LZ4, "lz4"},
            {arrow::Compression::SNAPPY, "snappy"},
            {arrow::Compression::ZSTD, "zstd"}
          },
        // clang-format on
        parquetCompressionType, arrow::Compression::UNCOMPRESSED);

    if (overwriteFile == false && std::filesystem::exists(m_parquetFile))
      THROW_CONFIG_EX_XML("File " << m_parquetFile << " already exists.", config);
    XMLConfig::parseAttribute(config, ATTR_EXPORT_SIGNAL_NAME, m_parquetTraitsConfig.printSignalName, false);
    bool logSupportedSignals;
    XMLConfig::parseAttribute(config, ATTR_LOGTraitsConfig.printSignalName, false);
    bool logSupportedSignals;
    XMLConfig::parseAttribute(config, ATTR_LOG_SUPPORTED_SIGNALS, logSupportedSignals, false);

    if (logSupportedSignals)
      logListSupportedSignals();

    parquet::WriterProperties::Builder builder;
    builder.write_batch_size(parquetWriteBatchSize);
    builder.max_row_group_length(m_parquetMaxGroupRowSize);
    builder.compression(parquetCompressionType);

    m_parquetWriterProperties = builder.build();

    LOG4CXX_INFO(m_logger,
        "Config:"
            << "\n  async: " << std::boolalpha << m_async
            << "\n  write_batch_size: " << m_parquetWriterProperties->write_batch_size()
            << "\n  max_row_group_length: " << m_parquetWriterProperties->max_row_group_length());
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ParquetPublisher::onSignalReg(const SigName& sigName, const SigType& sigType)
  {
    // Check that all signals have the same type
    const SigSym* sigSymPtr = nullptr;
    for (const auto& ss : m_inputSigSyms)
    {
      if (ss.sigNameOrRegex.match(sigName))
      {
        sigSymPtr = &ss;
        break;
      }
    }
    if (!sigSymPtr)
      return;

    const auto sigTypeInfoPtr = getRegistry().getSigTypeInfo(sigType);
    assert(sigTypeInfoPtr);

    if (!m_registeredType)
    {
      m_registeredType = sigTypeInfoPtr->sigTypeId;
    }
    else if (m_registeredType != sigTypeInfoPtr->sigTypeId)
    {
      const auto firstSigTypeInfoPtr = getRegistry().getSigTypeInfo(m_registeredType);
      assert(firstSigTypeInfoPtr);
      THROW_CONFIG_EX_XML("Signals registered for parquet publishing have different types: '"
              << firstSigTypeInfoPtr->sigType << "' and '" << sigTypeInfoPtr->sigType
              << "'. All signals must have one type!",
          *m_configPtr);
    }

    if (!m_parquetTraitsPtr)
    {
      m_parquetTraitsPtr = sigTypeInfoPtr->parquetTraits.get();
      if (!m_parquetTraitsPtr)
        THROW_CONFIG_EX_XML("Parquet publishing is not supported for signal type '" << sigType << '\'', *m_configPtr);
    }

    const auto symIndex = m_symbolTable.getSymbolIndexCheckWildcard(sigSymPtr->symbolVenue.symbol);
    const auto venueIndex = m_symbolTable.getVenueIndexCheckWildcard(sigSymPtr->symbolVenue.venue);
    if (m_async)
      subscribe(sigType, sigName, symIndex, venueIndex, MEMBER_SIGNAL_CB(onSignalAsync), {});
    else
      subscribe(sigType, sigName, symIndex, venueIndex, MEMBER_SIGNAL_CB(onSignalSync), {});
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ParquetPublishe:postInitialize()
  {
    if (!m_registeredType)
    {
      LOG4CXX_WARN(m_logger, "No matching signals were registered, so parquet publishing will be disabled");
      return;
    }
    assert(m_parquetTraitsPtr);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ParquetPublisher::startRx()
  {
    if (m_parquetTraitsPtr)
    {
      PARQUET_ASSIGN_OR_THROW(m_parquetFileOutputStream, arrow::io::FileOutputStream::Open(m_parquetFile));

      m_parquetStreamWriter = parquet::StreamWriter{parquet::ParquetFileWriter::Open(m_parquetFileOutputStream,
          m_parquetTraitsPtr->schemaGenerator(m_parquetTraitsConfig), m_parquetWriterProperties)};

      m_parquetStreamWriter.SetMaxRowGroupSize(m_parquetMaxGroupRowSize);

      if (m_async)
      {
        m_running = true;
        m_workerThread = std::thread(&ParquetPublisher::asyncWorker, this);
      }
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ParquetPublisher::stopRx()
  {
    if (m_parquetFileOutputStream)
    {
      m_running = false;
      if (m_workerThread.joinable())
        m_workerThread.join();

      LOG4CXX_INFO(m_logger, m_rowsWritten << " rows written.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool ParquetPublisher::onSignalSync(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr)
  {
    assert(m_parquetTraitsPtr);

    std::unique_lock lock(m_writeMutex);
    if (m_parquetTraitsPtr->parquetWriter(
            m_parquetTraitsConfig, m_parquetStreamWriter, m_symbolTable, sigName, symbolVenueIndex, *sigPtr))
    {
      m_parquetStreamWriter << parquet::EndRow;
      ++m_rowsWritten;
    }
    return true;
  }
  //------------------------------------------------------------------------------------------------------------------//

  bool ParquetPublisher::onSignalAsync(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr)
  {
    assert(m_parquetTraitsPtr);
    if (m_running.load(std::memory_order_relaxed))
    {
      m_ringBuffer.emplace(sigName, symbolVenueIndex, sigPtr);
    }
    return true;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ParquetPublisher::logListSupportedSignals() const
  {
    std::vector<SigType> types;
    const auto& sigTypeList = getRegistry().getSigTypeInfoList();
    for (const auto sigType : sigTypeList)
    {
      if (sigType && sigType->parquetTraits)
        types.push_back(sigType->sigType);
    }
    if (types.empty())
      LOG4CXX_INFO(m_logger, "Parquet publishing: there are no supported signal types");
    else
      LOG4CXX_INFO(m_logger,
          "Parquet publishing: supported " << types.size() << " signal type(s): " << util::inLine(types, ", "));
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ParquetPublisher::asyncWorker()
  {
    assert(m_parquetTraitsPtr);

    try
    {
      util::setThreadAffinity(m_cpu);
    }
    catch (const std::exception& ex)
    {
      LOG4CXX_ERROR(m_logger, STACK_MSG("Could not bind thread to core " << m_cpu << '.', ex.what()));
    }

    bool haveData = true; // Save entire buffer content after getting stop command
    while (haveData || m_running.load(std::memory_order_relaxed))
    {
      typename RingBuffer::ValueType value;
      util::RBReadStatus status = m_ringBuffer.pop(value);

      if (status == util::RBReadStatus::OK)
      {
        haveData = true;
        const auto& sigName = std::get<SigName>(value);
        const auto symbolVenueIndex = std::get<SymbolVenueIndex>(value);
        const auto& sigPtr = std::get<SigPtr>(value);
        if (m_parquetTraitsPtr->parquetWriter(
                m_parquetTraitsConfig, m_parquetStreamWriter, m_symbolTable, sigName, symbolVenueIndex, *sigPtr))
        {
          m_parquetStreamWriter << parquet::EndRow;
          ++m_rowsWritten;
        }
      }
      else
      {
        haveData = false;
        __asm volatile("pause" ::: "memory"); // NOLINT(hicpp-no-assembler)
      }
    }
  }

  REGISTER_NODE_TYPE({}, "ParquetPublisher", [](Engine& engine, const tinyxml2::XMLElement& config) {
    return std::make_unique<ParquetPublisher>(engine, config);
  });
} // end namespace muse2
