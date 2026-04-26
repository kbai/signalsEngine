#include "ParquetConsBookPublisher.hpp"

#include <Muse2/Common/MarketDataIO.hpp>

#include <parquet/exception.h>

#include <shared_mutex>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  ParquetConsBookPublisher::ParquetConsBookPublisher(Engine& engine, const tinyxml2::XMLElement& config)
    : NodeBase(engine, config),
      m_venueCount(std::min(m_symbolTable.getVenueCount() - 1, ConsPriceBook::CONS_BOOK_VENUE_COUNT)),
      m_consPriceBooks(engine.getConsPriceBooks()),
      m_outputTimeShift(engine.getOutputTimeShift()),
      m_lastSeqNos(m_symbolTable.getSymbolCapacity(), 0)
  {
    if (m_venueCount == 0)
      THROW_CONFIG_EX_XML("No venues found. All venues must be pre-populated in SymbolTable.", m_configPtr);

    constexpr auto ATTR_FILE_NAME = "File";
    constexpr auto ATTR_OVERWRITE_FILE = "OverwriteFile";
    constexpr auto ATTR_LEVELS = "Levels";
    constexpr auto ATTR_TIMER_SIG = "TimerSig";
    constexpr auto ATTR_PARQUET_WRITE_BATCH_SIZE = "ParquetWriteBatchSize";
    constexpr auto ATTR_PARQUET_MAX_ROW_GROUP_SIZE = "ParquetMaxRowGroupSize";
    constexpr auto ATTR_PARQUET_COMPRESSION = "ParquetCompression";
    constexpr auto ATTR_ADD_ORDER_COUNTS = "OrderCounts";

    SigName timerSigName;
    uint64_t parquetWriteBatchSize;
    arrow::Compression::type parquetCompressionType;
    bool overwriteFile;
    m_levels = (m_consPriceBooks.empty()) ? BookSize(10) : m_consPriceBooks.front().getTrackLevels();

    XMLConfig::parseFormatAttribute(config, ATTR_FILE_NAME, m_parquetFile, m_engine.getFormatMap());
    XMLConfig::parseAttribute(config, ATTR_OVERWRITE_FILE, overwriteFile, false);
    XMLConfig::parseAttribute(config, ATTR_LEVELS, m_levels, m_levels);
    XMLConfig::parseAttribute(config, ATTR_ADD_ORDER_COUNTS, m_addOrderCounts, true);
    XMLConfig::parseAttribute(config, ATTR_TIMER_SIG, timerSigName, SigName("Timer"));
    XMLConfig::parseAttribute(config, ATTR_PARQUET_WRITE_BATCH_SIZE, parquetWriteBatchSize, uint64_t(16'348));
    XMLConfig::parseAttribute(
        config, ATTR_PARQUET_MAX_ROW_GROUP_SIZE, m_parquetMaxGroupRowSize, uint64_t(1'073'741'824));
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
      THROW_CONFIG_EX_XML("File " << m_parquetFile << " already exists.", m_configPtr);

    parquet::WriterProperties::Builder builder;
    builder.write_batch_size(parquetWriteBatchSize);
    builder.max_row_group_length(m_parquetMaxGroupRowSize);
    builder.compression(parquetCompressionType);

    m_parquetWriterProperties = builder.build();

    LOG4CXX_INFO(m_logger,
        "Config:\n"
            << "\n  write_batch_size: " << m_parquetWriterProperties->write_batch_size()
            << "\n  max_row_group_length: " << m_parquetWriterProperties->max_row_group_length());

    subscribe<TimerSignal>(timerSigName, MEMBER_SIGNAL_CB(onTimer));
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::shared_ptr<parquet::schema::GroupNode> ParquetConsBookPublisher::buildParquetSchema()
  {
    parquet::schema::NodeVector fields;

    fields.push_back(parquet::schema::PrimitiveNode::Make(
        "Symbol", parquet::Repetition::REQUIRED, parquet::Type::BYTE_ARRAY, parquet::ConvertedType::UTF8));

    fields.push_back(parquet::schema::PrimitiveNode::Make(
        "Time", parquet::Repetition::REQUIRED, parquet::Type::INT64, parquet::ConvertedType::INT_64));

    addSideFields(BookSide::BID, fields);
    addSideFields(BookSide::ASK, fields);

    return std::static_pointer_cast<parquet::schema::GroupNode>(
        parquet::schema::GroupNode::Make("schema", parquet::Repetition::REQUIRED, fields));
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ParquetConsBookPublisher::startRx()
  {
    PARQUET_ASSIGN_OR_THROW(m_parquetFileOutputStream, arrow::io::FileOutputStream::Open(m_parquetFile));

    m_parquetStreamWriter = parquet::StreamWriter{
        parquet::ParquetFileWriter::Open(m_parquetFileOutputStream, buildParquetSchema(), m_parquetWriterProperties)};

    m_parquetStreamWriter.SetMaxRowGroupSize(m_parquetMaxGroupRowSize);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ParquetConsBookPublisher::addSideFields(BookSide bookSide, parquet::schema::NodeVector& fields)
  {
    std::stringstream ss;

    for (BookSize level = 0; level < m_levels; ++level)
    {
      // PL price
      ss.str(std::string());
      ss.clear();
      ss << bookSide << '-' << level << "-Price";

      fields.push_back(parquet::schema::PrimitiveNode::Make(
          ss.str(), parquet::Repetition::REQUIRED, parquet::Type::INT64, parquet::ConvertedType::INT_64));

      // PL size
      ss.str(std::string());
      ss.clear();
      ss << bookSide << '-' << level << "-Size";

      fields.push_back(parquet::schema::PrimitiveNode::Make(
          ss.str(), parquet::Repetition::REQUIRED, parquet::Type::INT32, parquet::ConvertedType::INT_32));

      if (m_addOrderCounts)
      {
        // Order count
        ss.str(std::string());
        ss.clear();
        ss << bookSide << '-' << level << "-Orders";

        fields.push_back(parquet::schema::PrimitiveNode::Make(
            ss.str(), parquet::Repetition::REQUIRED, parquet::Type::INT32, parquet::ConvertedType::INT_32));
      }
    }

    for (BookSize level = 0; level < m_levels; ++level)
    {
      for (VenueIndex venueIndex = 1; venueIndex < m_venueCount + 1; ++venueIndex)
      {
        ss.str(std::string());
        ss.clear();
        ss << bookSide << '-' << level << "-Size-" << m_symbolTable.getVenue(venueIndex);

        fields.push_back(parquet::schema::PrimitiveNode::Make(
            ss.str(), parquet::Repetition::REQUIRED, parquet::Type::INT32, parquet::ConvertedType::INT_32));

        if (m_addOrderCounts)
        {
          ss.str(std::string());
          ss.clear();
          ss << bookSide << '-' << level << "-Orders-" << m_symbolTable.getVenue(venueIndex);

          fields.push_back(parquet::schema::PrimitiveNode::Make(
              ss.str(), parquet::Repetition::REQUIRED, parquet::Type::INT32, parquet::ConvertedType::INT_32));
        }
      }
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool ParquetConsBookPublisher::onTimer(
      const SigName&, SymbolVenueIndex symbolVenueIndex, const SharedSig<TimerSignal>&)
  {
    const auto symbolCount = m_symbolTale.getSymbolCount();

    if (symbolVenueIndex == SymbolVenueIndex::UNDEFINED)
    {
      for (SymbolIndex symbolIndex = 0; symbolIndex < symbolCount; ++symbolIndex)
        writeBook(symbolIndex);
    }
    else if (m_symbolTale.isVenueless(symbolVenueIndex))
    {
      writeBook(m_symbolTable.toSymbolIndex(symbolVenueIndex));
    }

    return true;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ParquetConsBookPublisher::writeBook(SymbolIndex symbolIndex)
  {
    auto& book = m_consPriceBooks[symbolIndex];

    std::shared_lock lock(book);

    if (m_lastSeqNos[symbolIndex] >= book.getTrackLevelsSeqNo())
      return;

    m_parquetStreamWriter << m_symbolTable.getSymbol(symbolIndex).str;
    m_parquetStreamWriter << book.getTime().time_since_epoch().count();

    writeBookSide(book.get<BookSide::BID>());
    writeBookSide(book.get<BookSide::ASK>());

    m_parquetStreamWriter << parquet::EndRow;

    ++m_rowsWritten;

    m_lastSeqNos[symbolIndex] = book.getTrackLevelsSeqNo();

    /*constexpr uint32_t CHUNK = 100000;
    if (m_rowsWritten % CHUNK == 0)
    {
      std::cout << m_rowsWritten << std::endl;

      auto now = Clock::nonBulletNow);

      if (m_t0.time_since_epoch().count())
      {
        std::cout << ((now - m_t0) / CHUNK) << std::endl;
      }

      m_t0 = now;
    }*/
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ParquetConsBookPublisher::writeBookSide(const ConsPriceBook::ConsPriceBookSide& bookSide)
  {
    const auto endItr = bookSide.end();

    {
      BookSize level = 0;

      for (auto itr = bookSide.begin(); level < m_levels && itr != endItr; ++itr, ++level)
      {
        m_parquetStreamWriter << int64_t(itr->price * 10000);
        m_parquetStreamWriter << int32_t(itr->size);
        if (m_addOrderCounts)
          m_parquetStreamWriter << int32_t(itr->orderCount);
      }

      for (; level < m_levels; ++level)
      {
        m_parquetStreamWriter << int64_t(0) << int32_t(0);
        if (m_addOrderCounts)
          m_parquetStreamWriter << int32_t(0);
      }
    }

    {
      BookSize level = 0;

      for (auto itr = bookSide.begin(); level < m_levels && itr != endItr; ++itr, ++level)
      {
        for (VenueIndex venueIndex = 0; venueIndex < m_venueCount; ++venueIndex)
        {
          m_parquetStreamWriter << int32_t(itr->venueSizes[venueIndex].size);
          if (m_addOrderCounts)
            m_parquetStreamWriter << int32_t(itr->venueSizes[venueIndex].orderCount);
        }
      }

      for (; level < m_levels; ++level)
      {
        for (VenueIndex venueIndex = 0; venueIndex < m_venueCount; ++venueIndex)
        {
          m_parquetStreamWriter << int32_t(0);
          if (m_addOrderCounts)
            m_parquetStreamWriter << int32_t(0);
        }
      }
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ParquetConsBookPublisher::stopRx()
  {
    //m_parquetStreamWriter << parquet::EndRowGroup;
    //(void)m_parquetFileOutputStream->Close();
    LOG4CXX_INFO(m_logger, m_rowsWritten << " rows written.");
  }

  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_NODE_TYPE({}, "ParquetConsBookPublisher", [](Engine& engine, const tinyxml2::XMLElement& config) {
    return std::make_unique<ParquetConsBookPublisher>(engine, config);
  });

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
