#pragma once

#include "Signal.hpp"

#include <Muse2/Util/ShmemLVC.hpp>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  using util::Local, util::SharedNew, util::SharedResume, util::SharedAttach;

  class SigLVC
  {
  public:
    static constexpr uint64_t MAGIC = 0xccc88fff83720001;
    using SeqNo = uint64_t;

  private:
    struct Header
    {
      SigName name;
      SigType type;
      SigDim maxVecSize;
    };

    struct Element
    {
      SeqNo seqNo;
      char sigBuf[/* maxSigSize */];
    };

    using ShmemLVC = util::ShmemLVC<alignof(Element), Header>;

  public:
    class WriteHandle : ShmemLVC::WriteHandle
    {
    public:
      WriteHandle() noexcept = default;
      WriteHandle(const WriteHandle&) noexcept = default;
      WriteHandle(WriteHandle&&) = default;
      ~WriteHandle() = default;

      WriteHandle& operator=(const WriteHandle&) noexcept = default;
      WriteHandle& operator=(WriteHandle&&) noexcept = default;

      void lock() noexcept { ShmemLVC::WriteHandle::lock(); }

      void unlock() noexcept { ShmemLVC::WriteHandle::unlock(); }

      SigHeader* getSigMem() noexcept
      {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        return reinterpret_cast<SigHeader*>(reinterpret_cast<Element*>(getObjMem())->sigBuf);
      }

      void setFilled(bool filled) noexcept { ShmemLVC::WriteHandle::setFilled(filled); }

      bool getFilled() const noexcept { return ShmemLVC::WriteHandle::getFilled(); }

    protected:
      explicit WriteHandle(const ShmemLVC::WriteHandle& wh) : ShmemLVC::WriteHandle(wh) {}

      friend class SigLVC;
    };

    SigLVC() = default;
    SigLVC(Local, SymbolVenueIndex capacity, SigSize maxSigSize);
    SigLVC(SharedNew, const std::string_view& instance, const SigSpec& sigSpec, SymbolVenueIndex symbolCapacity,
        SigSize maxSigSize, bool failIfExists, const std::string_view& name = std::string());

    // TODO: doc: If sigSpec.type or sigSpec.maxVecSize can be empty - corresponding
    //       specs are not checked for compatibility.
    SigLVC(SharedResume, const std::string_view& instance, const SigSpec& sigSpec, SymbolVenueIndex symbolCapacity,
        SigSize maxSigSize, const std::string_view& name = std::string());
    SigLVC(SharedAttach, const std::string_view& instance, const SigName& sigName,
        const std::string_view& name = std::string());
    SigLVC(const SigLVC& o) = delete;
    SigLVC(SigLVC&& o) noexcept;
    ~SigLVC() = default;

    SigLVC& operator=(const SigLVC& o) = delete;
    SigLVC& operator=(SigLVC&& o) noexcept;

    bool isInitialized() const noexcept { return m_lvc.isInitialized(); }

    SigSpec getSigSpec() const;

    SigSize getMaxSigSize() const noexcept
    {
      assert(isInitialized());
      return calcMaxSigSize(m_lvc.getObjSize());
    }

    SymbolVenueIndex getCapacity() const noexcept { return m_capacity; }

    SeqNo clear(SymbolVenueIndex symbolVenueIndex) noexcept
    {
      assert(isInitialized());

      SeqNo seqNo;

      m_lvc.write(
          symbolVenueIndex, [&](volatile std::byte * mem) noexcept {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
            auto elemPtr = reinterpret_cast<volatile Element*>(mem);
            seqNo = ++(elemPtr->seqNo);
            return false;
          });

      return seqNo;
    }

    SeqNo write(SymbolVenueIndex symbolVenueIndex, const SigHeader& sig) noexcept
    {
      assert(isInitialized());
      assert(sig.sigSize <= m_lvc.getObjSize());
      assert(symbolVenueIndex < m_capacity);

      SeqNo seqNo;

      m_lvc.write(
          symbolVenueIndex, [&](auto mem) noexcept {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
            auto elemPtr = reinterpret_cast<Element*>(mem);
            std::memcpy(elemPtr->sigBuf + 0, &sig, sig.sigSize);
            seqNo = ++(elemPtr->seqNo);
            return true;
          });

      return seqNo;
    }

    bool read(SymbolVenueIndex symbolVenueIndex, SeqNo& seqNo, SigHeader& sig) const
    {
      assert(isInitialized());
      assert(symbolVenueIndex < m_capacity);

      return m_lvc.read(
          symbolVenueIndex, [&](auto mem) noexcept {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
            auto elemPtr = reinterpret_cast<const Element*>(mem);
            seqNo = elemPtr->seqNo;
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
            auto lvcSigDataPtr = reinterpret_cast<const SigHeader*>(elemPtr->sigBuf);
            std::memcpy(&sig, lvcSigDataPtr, lvcSigDataPtr->sigSize);
          });
    }

    WriteHandle getWriteHandle(SymbolVenueIndex symbolVenueIndex) noexcept
    {
      assert(symbolVenueIndex < m_capacity);
      return WriteHandle(m_lvc.getWriteHandle(symbolVenueIndex));
    }

  private:
    ShmemLVC m_lvc;
    uint32_t m_capacity = 0; // redundant for speedy access

    static uint32_t calcElementSize(SigSize maxSigSize) { return sizeof(Element) + maxSigSize; }

    static SigSize calcMaxSigSize(uint32_t elementSize) { return elementSize - sizeof(Element); }

    static std::string buildShmemName(
        const std::string_view& instance, const SigName& sigName, const std::string_view& name);
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
