#pragma once

#include "SigLVC.hpp"

#include <Muse2/Util/ShmemRingBuffer.hpp>
#include <Muse2/Util/SpinMutex.hpp>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  class SigConflRingBuffer
  {
  public:
    using SeqNo = uint64_t;
    using SignalIndex = uint32_t;
    using ReadStatus = util::ShmemRingBuffer::ReadStatus;
    using Cookie = util::ShmemRingBuffer::Cookie;

    struct ReadSigInfo
    {
      bool isGood;
      SignalIndex signalIndex;
      SymbolVenueIndex symbolVenueIndex;
      SeqNo seqNo;
    };

    static constexpr util::ShmemRingBuffer::Magic RB_MAGIC = 0xbbb387baf7630001;

    SigConflRingBuffer() = default;

    SigConflRingBuffer(SharedNew, const std::string_view& instance, const std::string_view& name, uint32_t rbCapacity,
        SymbolVenueIndex capacity, const std::vector<std::tuple<SigSpec, SigSize>>& sigSpecsAndSizes,
        bool failIfExists);

    SigConflRingBuffer(SharedResume, const std::string_view& instance, const std::string_view& name,
        uint32_t rbCapacity, SymbolVenueIndex symbolCapacity,
        const std::vector<std::tuple<SigSpec, SigSize>>& sigSpecsAndSizes = {});

    SigConflRingBuffer(SharedAttach, const std::string_view& instance, const std::string_view& name);

    SigConflRingBuffer(const SigConflRingBuffer& o) = delete;

    SigConflRingBuffer(SigConflRingBuffer&& o) noexcept;

    ~SigConflRingBuffer() = default;

    SigConflRingBuffer& operator=(const SigConflRingBuffer& o) = delete;

    SigConflRingBuffer& operator=(SigConflRingBuffer&& o) noexcept;

    bool isInitialized() const { return m_rb.isInitialized(); }

    SigSize getMaxSigSize() const noexcept
    {
      assert(isInitialized());
      return m_maxSigSize;
    }

    uint32_t getCapacity() const
    {
      assert(isInitialized());
      return m_rb.getCapacity();
    }

    std::vector<SigSpec> getSignalSpecs() const;

    SeqNo push(SignalIndex signalIndex, SymbolVenueIndex symbolIndex, const SigHeader& sig);

    SeqNo pushBad(SignalIndex signalIndex, SymbolVenueIndex symbolIndex, NanoTimestamp time);

    Cookie startRead() const
    {
      assert(isInitialized());
      return m_rb.startRead();
    }

    ReadStatus read(SigConflRingBuffer::Cookie& cookie, ReadSigInfo& sigInfo, SigHeader& sig) const;

  private:
    struct Header
    {
      SignalIndex sigCount;
      SigName sigNames[];
    };

    struct RBRecord
    {
      SignalIndex signalIndex;
      SymbolVenueIndex symbolIndex;
      SeqNo seqNo;
    };

    util::ShmemRingBuffer m_rb;
    std::vector<SigLVC> m_lvcs;
    std::vector<util::SpinMutex> m_lvcMutexes;
    SignalIndex m_sigCount;
    SigSize m_maxSigSize;
    mutable std::vector<SeqNo> m_readSeqNos;

    uint32_t seqNoArrayIndex(SignalIndex signalIndex, SymbolVenueIndex symbolIndex) const
    {
      return m_sigCount * signalIndex + symbolIndex;
    }

    static uint32_t calcHeaderSize(uint32_t sigCount) { return sizeof(Header) + sizeof(SigName) * sigCount; }
    static std::string buildRbShmemName(const std::string_view& instance, const SigName& sigName);
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
