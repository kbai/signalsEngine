#include "FilePublisher.hpp"

#include <Muse2/Common/Registry.hpp>

#include <Muse2/Util/Sys.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  FilePublisher::FilePublisher(Engine& engine, const tinyxml2::XMLElement& config)
    : NodeBase(engine, config), m_sigFileWriter(engine.getSymbolTable(), config, engine.getFormatMap())
  {
    constexpr uint32_t DEFAULT_RING_BUFFER_CAPACITY = 2048;
    constexpr bool DEFAULT_ASYNC = true;

    uint32_t ringBufferCapacity;

    XMLConfig::parseAttribute(config, "AsyncCapacity", ringBufferCapacity, DEFAULT_RING_BUFFER_CAPACITY);
    XMLConfig::parseAttribute(config, "Async", m_async, DEFAULT_ASYNC);

    if (m_async)
      m_ringBuffer = RingBuffer(ringBufferCapacity);

    subscribe(parseSigSymList(), MEMBER_SIGNAL_CB(onSignal), MEMBER_BAD_SIGNAL_CB(onBadSignal));
  }

  //------------------------------------------------------------------------------------------------------------------//

  void FilePublisher::startRx()
  {
    m_running = true;

    m_sigFileWriter.open(m_engine, m_engine.getSubscribedSignals(*this));

    if (m_async)
      m_fileWriterThread = std::thread(&FilePublisher::runFileWriter, this);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void FilePublisher::preStopRx() { m_running = false; }

  //------------------------------------------------------------------------------------------------------------------//

  void FilePublisher::stopRx()
  {
    if (m_fileWriterThread.joinable())
      m_fileWriterThread.join();

    if (m_sigFileWriter.isOpen())
      m_sigFileWriter.writeSymbolTable();
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool FilePublisher::onSignal(const SigName& sigName, SymbolVenueIndex symbolIndex, const SigPtr& sigPtr)
  {
    if (_likely(m_async))
    {
      m_ringBuffer.emplace(sigName, symbolIndex, sigPtr);
    }
    else
    {
      std::scoped_lock lock(m_mutex);
      writeSigToFile(sigName, symbolIndex, sigPtr);
    }

    return true;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void FilePublisher::onBadSignal(const SigName& sigName, SymbolVenueIndex symbolIndex, NanoTimestamp ts)
  {
    if (_likely(m_async))
    {
      m_ringBuffer.emplace(sigName, symbolIndex, ts);
    }
    else
    {
      std::scoped_lock lock(m_mutex);
      writeSigToFile(sigName, symbolIndex, ts);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void FilePublisher::runFileWriter()
  {
    util::setThreadName("FilePubAsync");

    RingBufPayload payload;

    while (m_running.load(std::memory_order_relaxed))
    {
      switch (m_ringBuffer.pop(payload))
      {
        case util::RBReadStatus::OK: writeSigToFile(payload.sigName, payload.symbolIndex, payload.data); break;

        case util::RBReadStatus::TOO_SLOW: LOG4CXX_WARN(m_logger, "Too slow writing to file... Losing data."); break;

        default: break;
      }
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void FilePublisher::writeSigToFile(
      const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const std::variant<SigPtr, NanoTimestamp>& data)
  {
    if (auto sigPtrPtr = std::get_if<SigPtr>(&data))
    {
      m_sigFileWriter.write(sigName, symbolVenueIndex, **sigPtrPtr);
    }
    else
      m_sigFileWriter.writeBad(sigName, symbolVenueIndex, std::get<NanoTimestamp>(data));
  }

  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_NODE_TYPE({}, "FilePublisher", [](Engine& engine, const tinyxml2::XMLElement& config) {
    return std::make_unique<FilePublisher>(engine, config);
  });

  //------------------------------------------------------------------------------------------------------------------//
} //namespace muse2::comp
