#include "SigConflRingBuffer.hpp"

#include "Exception.hpp"

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//
  std::string SigConflRingBuffer::buildRbShmemName(const std::string_view& instance, const SigName& sigName)
  {
    std::stringstream ss;
    ss << "muse2-" << instance << "-crb-" << sigName.str;
    return ss.str();
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigConflRingBuffer::SigConflRingBuffer(SharedNew, const std::string_view& instance, const std::string_view& name,
      uint32_t rbCapacity, SymbolVenueIndex symbolCapacity,
      const std::vector<std::tuple<SigSpec, SigSize>>& sigSpecsAndSizes, bool failIfExists)
  {
    assert(!name.empty());
    assert(rbCapacity);
    assert(symbolCapacity);
    assert(!sigSpecsAndSizes.empty());

    try
    {
      m_sigCount = sigSpecsAndSizes.size();

      m_rb = util::ShmemRingBuffer(
          SharedNew(), buildRbShmemName(instance, name), RB_MAGIC, sizeof(RBRecord), rbCapacity,
          calcHeaderSize(m_sigCount),
          [&](void* buf) {
            auto h = reinterpret_cast<Header*>(buf); // NOLINT
            h->sigCount = m_sigCount;
            for (std::size_t i = 0; i < m_sigCount; i++)
              h->sigNames[i] = std::get<SigSpec>(sigSpecsAndSizes[i]).name;
          },
          failIfExists);

      m_maxSigSize = 0;
      m_lvcs.reserve(m_sigCount);

      for (auto& sigSpecAndSize : sigSpecsAndSizes)
      {
        auto maxSigSize = std::get<SigSize>(sigSpecAndSize);

        m_lvcs.emplace_back(
            SharedNew(), instance, std::get<SigSpec>(sigSpecAndSize), symbolCapacity, maxSigSize, failIfExists, name);

        m_maxSigSize = std::max(m_maxSigSize, maxSigSize);
      }

      m_lvcMutexes = std::vector<util::SpinMutex>(m_sigCount);
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX(ex, "Could not create Confl Ring Buffer '" << name << "'.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigConflRingBuffer::SigConflRingBuffer(SharedResume, const std::string_view& instance, const std::string_view& name,
      uint32_t rbCapacity, SymbolVenueIndex symbolCapacity,
      const std::vector<std::tuple<SigSpec, SigSize>>& sigSpecsAndSizes)
  {
    assert(!name.empty());
    assert(rbCapacity);
    assert(symbolCapacity);

    try
    {
      m_rb = util::ShmemRingBuffer(SharedResume(), buildRbShmemName(instance, name), RB_MAGIC, sizeof(RBRecord),
          rbCapacity, [](void* headerBuf) {
            auto headerPtr = reinterpret_cast<Header*>(headerBuf); // NOLINT
            return calcHeaderSize(headerPtr->sigCount);
          });

      // Check signals
      auto headerPtr = reinterpret_cast<const Header*>(m_rb.getClientHeader()); // NOLINT

      m_sigCount = headerPtr->sigCount;

      // Make sure that all expected signames are listed in the header of the ring buffer.
      for (auto& sigSpecAnsSize : sigSpecsAndSizes)
      {
        auto& sigName = std::get<SigSpec>(sigSpecAnsSize).name;

        if (std::find(headerPtr->sigNames + 0, headerPtr->sigNames + headerPtr->sigCount, sigName)
            == headerPtr->sigNames + headerPtr->sigCount)
        {
          std::stringstream ss;
          ss << "Signal '" << sigName << "' is not in expected.";
          throw std::runtime_error(ss.str());
        }
      }

      // Create LVCs
      m_maxSigSize = 0;
      m_lvcs.reserve(m_sigCount);

      for (SignalIndex i = 0; i < m_sigCount; i++)
      {
        auto& shSigName = headerPtr->sigNames[i];

        SigSpec reqSigSpec;
        SigSize reqMaxSigSize = 0;

        auto itr = std::find_if(sigSpecsAndSizes.begin(), sigSpecsAndSizes.end(),
            [&](auto& s) { return std::get<SigSpec>(s).name == shSigName; });

        if (itr != sigSpecsAndSizes.end())
        {
          reqSigSpec = std::get<SigSpec>(*itr);
          reqMaxSigSize = std::get<SigSize>(*itr);
        }
        else
        {
          reqSigSpec.name = shSigName;
        }

        m_lvcs.emplace_back(SharedResume(), instance, reqSigSpec, symbolCapacity, reqMaxSigSize, name);

        m_maxSigSize = std::max(m_maxSigSize, m_lvcs.back().getMaxSigSize());
      }

      m_lvcMutexes = std::vector<util::SpinMutex>(m_sigCount);
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX(ex, "Could not resume Confl Ring Buffer '" << name << "'.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigConflRingBuffer::SigConflRingBuffer(SharedAttach, const std::string_view& instance, const std::string_view& name)
  {
    assert(!name.empty());

    try
    {
      m_rb = util::ShmemRingBuffer(SharedAttach(), buildRbShmemName(instance, name), RB_MAGIC, [](void* headerBuf) {
        auto headerPtr = reinterpret_cast<Header*>(headerBuf); // NOLINT
        return calcHeaderSize(headerPtr->sigCount);
      });

      auto headerPtr = reinterpret_cast<const Header*>(m_rb.getClientHeader()); // NOLINT

      m_sigCount = headerPtr->sigCount;

      // Create LVCs
      m_maxSigSize = 0;
      m_lvcs.reserve(m_sigCount);

      for (SignalIndex i = 0; i < m_sigCount; i++)
      {
        auto& shSigName = headerPtr->sigNames[i];

        m_lvcs.emplace_back(SharedAttach(), instance, shSigName, name);

        m_maxSigSize = std::max(m_maxSigSize, m_lvcs.back().getMaxSigSize());
      }

      m_readSeqNos.resize(m_sigCount * m_lvcs.front().getCapacity(), 0);
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX(ex, "Could not attach to Confl Ring Buffer '" << name << "'.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigConflRingBuffer::SigConflRingBuffer(SigConflRingBuffer&& o) noexcept
    : m_rb(std::move(o.m_rb)),
      m_lvcs(std::move(o.m_lvcs)),
      m_lvcMutexes(std::move(o.m_lvcMutexes)),
      m_sigCount(o.m_sigCount),
      m_maxSigSize(o.m_maxSigSize),
      m_readSeqNos(std::move(o.m_readSeqNos))
  {}

  //------------------------------------------------------------------------------------------------------------------//

  SigConflRingBuffer& SigConflRingBuffer::operator=(SigConflRingBuffer&& o) noexcept
  {
    m_rb = std::move(o.m_rb);
    m_lvcs = std::move(o.m_lvcs);
    m_lvcMutexes = std::move(o.m_lvcMutexes);
    m_sigCount = o.m_sigCount;
    m_maxSigSize = o.m_maxSigSize;
    m_readSeqNos = std::move(o.m_readSeqNos);
    return *this;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::vector<SigSpec> SigConflRingBuffer::getSignalSpecs() const
  {
    std::vector<SigSpec> v;
    v.reserve(m_sigCount);

    for (SignalIndex i = 0; i < m_sigCount; i++)
      v.emplace_back(m_lvcs[i].getSigSpec());

    return v;
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigConflRingBuffer::SeqNo SigConflRingBuffer::push(
      SignalIndex signalIndex, SymbolVenueIndex symbolIndex, const SigHeader& sig)
  {
    assert(isInitialized());
    assert(sig.sigSize <= getMaxSigSize());

    m_lvcMutexes[signalIndex].lock();
    auto seqNo = m_lvcs[signalIndex].write(symbolIndex, sig);
    m_lvcMutexes[signalIndex].unlock();

    m_rb.push([&](auto buf) noexcept {
      auto recPtr = reinterpret_cast<RBRecord*>(buf); // NOLINT
      std::memcpy(&recPtr->signalIndex, &signalIndex, sizeof(SignalIndex));
      std::memcpy(&recPtr->symbolIndex, &symbolIndex, sizeof(SymbolVenueIndex));
      std::memcpy(&recPtr->seqNo, &seqNo, sizeof(SeqNo));
    });

    return seqNo;
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigConflRingBuffer::SeqNo SigConflRingBuffer::pushBad(
      SignalIndex signalIndex, SymbolVenueIndex symbolIndex, NanoTimestamp)
  {
    assert(isInitialized());
    m_lvcMutexes[signalIndex].lock();
    auto seqNo = m_lvcs[signalIndex].clear(symbolIndex);
    m_lvcMutexes[signalIndex].unlock();

    m_rb.push([&](auto buf) noexcept {
      auto recPtr = reinterpret_cast<RBRecord*>(buf); // NOLINT
      std::memcpy(&recPtr->signalIndex, &signalIndex, sizeof(SignalIndex));
      std::memcpy(&recPtr->symbolIndex, &symbolIndex, sizeof(SymbolVenueIndex));
      std::memcpy(&recPtr->seqNo, &seqNo, sizeof(SeqNo));
    });

    return seqNo;
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigConflRingBuffer::ReadStatus SigConflRingBuffer::read(
      SigConflRingBuffer::Cookie& cookie, ReadSigInfo& sigInfo, SigHeader& sig) const
  {
    assert(isInitialized());
    assert(!m_readSeqNos.empty());

    while (true)
    {
      auto readStatus = m_rb.read(
          cookie, [&](void* buf) noexcept {
            auto rbRecPtr = reinterpret_cast<RBRecord*>(buf); // NOLINT
            sigInfo.symbolVenueIndex = rbRecPtr->symbolIndex;
            sigInfo.signalIndex = rbRecPtr->signalIndex;
            sigInfo.seqNo = rbRecPtr->seqNo;
          });

      if (readStatus == ReadStatus::OK)
      {
        auto& readSeqNo = m_readSeqNos[seqNoArrayIndex(sigInfo.signalIndex, sigInfo.symbolVenueIndex)];
        if (readSeqNo >= sigInfo.seqNo)
          continue;

        sigInfo.isGood = m_lvcs[sigInfo.signalIndex].read(sigInfo.symbolVenueIndex, sigInfo.seqNo, sig);

        readSeqNo = sigInfo.seqNo;
      }

      return readStatus;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
