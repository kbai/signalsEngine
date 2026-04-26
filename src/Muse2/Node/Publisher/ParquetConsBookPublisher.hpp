#pragma once

#include <Muse2/Common/NodeBase.hpp>

#include <Muse2/StdSig/TimerSignal.hpp>

#include <arrow/io/file.h>

#include <parquet/stream_writer.h>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  class ParquetConsBookPublisher final : public NodeBase
  {
  public:
    ParquetConsBookPublisher(Engine& engine, const tinyxml2::XMLElement& config);

    void startRx() final;
    void stopRx() final;

  private:
    uint64_t m_parquenyxml2::XMLElement& config);

    void startRx() final;
    void stopRx() final;

  private:
    uint64_t m_parquetMaxGroupRowSize;
    std::shared_ptr<parquet::WriterProperties> m_parquetWriterProperties;
    BookSize m_levels;
    bool m_addOrderCounts;
    const uint32_t m_venueCount;
    const std::vector<ConsPriceBook>& m_consPriceBooks;
    const Clock::Duration m_outputTimeShift;
    std::filesystem::path m_parquetFile;
    std::shared_ptr<arrow::io::FileOutputStream> m_parquetFileOutputStream;
    parquet::StreamWriter m_parquetStreamWriter;
    uint32_t m_rowsWritten = 0;
    std::vector<PriceBookSeqNo> m_lastSeqNos;

    //NanoTimestamp m_t0;

    bool onTimer(const SigName&, SymbolVenueIndex symbolVenueIndex, const SharedSig<TimerSignal>& sigPtr);
    std::shared_ptr<parquet::schema::GroupNode> buildParquetSchema();
    void addSideFields(BookSide bookSide, parquet::schema::NodeVector& fields);
    void writeBook(SymbolIndex symbolIndex);
    void writeBookSide(const ConsPriceBook::ConsPriceBookSide& bookSide);
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
