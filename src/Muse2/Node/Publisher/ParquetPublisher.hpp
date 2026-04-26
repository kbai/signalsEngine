#pragma once

#include <Muse2/Common/NodeBase.hpp>
#include <Muse2/Util/RingBuffer.hpp>
#include <Muse2/Util/Sys.hpp>

#include <arrow/io/file.h>

#include <parquet/stream_writer.h>

namespace muse2
{
  class ParquetPublisher : public NodeBase
  {
  public:
    using RingBuffer
        = util::BlockingRingBuffer<std::tuple<SigName, SymbolVenueIndex, SigPtr>, util::SpinMutex, util::NoOpMutex>;

    ParquetPublisher(Engine& engine, const tinyxml2::XMLElement& config);
    void onSignalReg(const SigName& sigName, const SigType& sigType) final;
    void postInitialize() final;
    void startRx() final;
    void stopRx() final;

  private:
    bool onSignalSync(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr);
    bool onSignalAsync(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr);
    void logListSupportedSignals() const;
    void asyncWorker();

    std::filesystem::path m_parquetFile;
    uint64_t m_parquetMaxGroupRowSize;
    std::shared_ptr<parquet::WriterProperties> m_parquetWriterProperties;
    std::shared_ptr<arrow::io::FileOutputStream> m_parquetFileOutputStream;
    parquet::StreamWriter m_parquetStreamWriter;
    ParquetTraits::Config m_parquetTraitsConfig;
    std::vector<SigSym> m_inputSigSyms;
    SigTypeID m_registeredType = 0;
    const ParquetTraits* m_parquetTraitsPtr = nullptr;
    std::size_t m_rowsWritten = 0;
    bool m_async;

    // Members for sync implementation
    util::SpinMutex m_writeMutex;

    // Members for async implementation
    int m_cpu = -1;
    std::atomic<bool> m_running = false;
    RingBuffer m_ringBuffer;
    std::thread m_workerThread;
  };
} // namespace muse2
