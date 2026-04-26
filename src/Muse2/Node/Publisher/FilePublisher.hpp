#pragma once

#include <Muse2/Common/NodeBase.hpp>

#include <Muse2/Common/SigWriter/SigFileWriter.hpp>

#include <Muse2/Util/RingBuffer.hpp>

#include <atomic>
#include <thread>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  class FilePublisher final : public NodeBase
  {
  public:
    FilePublisher(Engine& engine, const tinyxml2::XMLElement& config);

    void startRx() final;
    void preStopRx() final;
    void stopRx() final;

  private:
    struct RingBufPayload
    {
      SigName sigName;
      SymbolVenueIndex symbolIndex;
      std::variant<SigPtr, NanoTimestamp> data;

      RingBufPayload() = default;

      RingBufPayload(SigName name, SymbolVenueIndex index, std::variant<SigPtr, NanoTimestamp> d)
        : sigName(name), symbolIndex(index), data(std::move(d))
      {}
    };

    bool m_async;
    std::atomic<bool> m_running = false;
    std::thread m_fileWriterThread;
    util::SpinMutex m_mutex;
    SigFileWriter m_sigFileWriter;

    using RingBuffer = util::BlockingRingBuffer<RingBufPayload, util::SpinMutex, util::NoOpMutex>;
    RingBuffer m_ringBuffer;

    bool onSignal(const SigName& sigName, SymbolVenueIndex symbolIndex, const SigPtr& sigPtr);
    void onBadSignal(const SigName& sigName, SymbolVenueIndex symbolIndex, NanoTimestamp ts);
    void runFileWriter();
    void writeSigToFile(
        const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const std::variant<SigPtr, NanoTimestamp>& data);
  };

  //------------------------------------------------------------------------------------------------------------------//
} // namespace muse2::comp
