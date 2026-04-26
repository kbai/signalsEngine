#pragma once

#include <Muse2/Common/Signal.hpp>

#include <Muse2/Util/ShmemRingBuffer.hpp>
#include <boost/interprocess/mapped_region.hpp>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  using util::Local, util::SharedNew, util::SharedResume, util::SharedAttach;

  class SigRingBuffer
  {
  public:
    using SeqNo = uint64_t;
    using SignalIndex = uint32_t;
    using ReadStatus = util::BinRingBuffer::ReadStatus;
    using Cookie = util::BinRingBuffer::Cookie;

    struct ReadSigInfo
    {
      bool isGood;
      SignalIndex signalIndex;
      SymbolVenueIndex symbolVenueIndex;
      SeqNo seqNo;
    };

    static constexpr util::ShmemRingBuffer::Magic MAGIC = 0xddd763ff8ba20001;

    SigRingBuffer() = default;

    SigRingBuffer(SharedNew, const std::string_view& instance, const std::string_view& name, uint32_t rbCapacity,
        const std::vector<std::tuple<SigSpec, SigSize>>& sigSpecsAndSizes, bool failIfExists = false);

    SigRingBuffer(SharedResume, const std::string_view& instance, const std::string_view& name, uint32_t rbCapacity,
        const std::vector<std::tuple<SigSpec, SigSize>>& sigSpecsAndSizes = {});

    SigRingBuffer(SharedAttach, const std::string_view& instance, const std::string_view& name);

    SigRingBuffer(const SigRingBuffer&) = delete;

    SigRingBuffer(SigRingBuffer&&) noexcept;

    ~SigRingBuffer() = default;

    SigRingBuffer& operator=(const SigRingBuffer& o) = delete;

    SigRingBuffer& operator=(SigRingBuffer&& o) noexcept;

    bool isInitialized() const { return m_ringBuffer.isInitialized(); }

    SigSize getMaxSigSize() const noexcept
    {
      assert(isInitialized());
      return calcMaxSigSize(m_ringBuffer.getObjSize());
    }

    uint32_t getCapacity() const
    {
      assert(isInitialized());
      return m_ringBuffer.getCapacity();
    }

    std::vector<SigSpec> getSignalSpecs() const;

    void push(SignalIndex signalIndex, SymbolVenueIndex symbolIndex, const SigHeader& sig)
    {
      assert(sig.sigSize <= getMaxSigSize());

      SeqNo seqNo = 0;

      m_ringBuffer.push([&](auto buf) noexcept {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        auto recPtr = reinterpret_cast<Record*>(buf);
        std::memcpy(&recPtr->signalIndex, &signalIndex, sizeof(SignalIndex));
        std::memcpy(&recPtr->symbolIndex, &symbolIndex, sizeof(SymbolVenueIndex));
        std::memcpy(&recPtr->seqNo, &seqNo, sizeof(SeqNo));
        std::memcpy(&recPtr->sig, &sig, sig.sigSize);
      });
    }

    void pushBad(SignalIndex signalIndex, SymbolVenueIndex symbolIndex, NanoTimestamp time)
    {
      push(signalIndex, symbolIndex, SigHeader(SigHeaderOnly(), time));
    }

    Cookie startRead() const
    {
      assert(isInitialized());
      return m_ringBuffer.startRead();
    }

    ReadStatus read(SigRingBuffer::Cookie& cookie, ReadSigInfo& sigInfo, SigHeader& sig) const
    {
      assert(isInitialized());

      return m_ringBuffer.read(
          cookie, [&](void* buf) noexcept {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
            auto rbRecPtr = reinterpret_cast<Record*>(buf);
            std::memcpy(&sigInfo.symbolVenueIndex, &rbRecPtr->symbolIndex, sizeof(SymbolVenueIndex));
            std::memcpy(&sigInfo.signalIndex, &rbRecPtr->signalIndex, sizeof(SignalIndex));
            std::memcpy(&sigInfo.seqNo, &rbRecPtr->seqNo, sizeof(SeqNo));
            std::memcpy(&sig, &rbRecPtr->sig[0], rbRecPtr->sig->sigSize);
            sigInfo.isGood = !sig._headerOnly;
          });
    }

  private:
    struct SigSpecHeader
    {
      SigName name;
      SigType type;
      SigDim maxVecSize;
    };

    struct Header
    {
      uint32_t sigCount;
      SigSpecHeader sigSpecs[];
    };

    struct Record
    {
      SignalIndex signalIndex;
      SymbolVenueIndex symbolIndex;
      SeqNo seqNo;
      SigHeader sig[];
    };

    util::ShmemRingBuffer m_ringBuffer;

    std::string buildShmemName(const std::string_view& instance, const std::string_view& name);
    static uint32_t calcHeaderSize(uint32_t sigCount) { return sizeof(Header) + sizeof(SigSpecHeader) * sigCount; }

    static uint32_t calcRecordSize(SigSize maxSigSize) { return sizeof(Record) + maxSigSize; }

    static SigSize calcMaxSigSize(uint32_t recordSize) { return recordSize - sizeof(Record); }
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
