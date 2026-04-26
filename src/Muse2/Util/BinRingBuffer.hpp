#pragma once

#include "ShmemTypes.hpp"

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace muse2::util
{

  /**
   * Multiple writers, multiple readers, bounded, non-blocking ring buffer with binary semantic.
   */
  class BinRingBuffer
  {
  public:
    enum class ReadStatus
    {
      OK,
      NO_DATA,
      TOO_SLOW
    };

    using Cookie = uint64_t;

    static uint32_t calcRingBufSize(uint32_t objSize, uint32_t capacity) { return sizeof(Ring) + objSize * capacity; }

    BinRingBuffer() noexcept = default;
    BinRingBuffer(Local, uint32_t objSize, uint32_t capacity) noexcept;
    BinRingBuffer(SharedNew, void* buf, uint32_t objSize, uint32_t capacity) noexcept;
    BinRingBuffer(SharedResume, void* buf, uint32_t objSize, uint32_t capacity);
    BinRingBuffer(SharedAttach, void* buf) noexcept;
    BinRingBuffer(const BinRingBuffer&) = delete;
    BinRingBuffer(BinRingBuffer&&) noexcept;

    ~BinRingBuffer() noexcept { cleanup(); }

    BinRingBuffer& operator=(const BinRingBuffer& o) = delete;
    BinRingBuffer& operator=(BinRingBuffer&& o) noexcept;

    bool isInitialized() const noexcept { return m_ringPtr != nullptr; }

    uint32_t getObjSize() const noexcept { return m_objSize; }

    uint32_t getCapacity() const noexcept { return m_capacity; }

    void* getBuffer() noexcept { return static_cast<void*>(m_ringPtr); }

    void push(const void* valPtr) noexcept
    {
      assert(isInitialized());

      uint64_t seq = __atomic_fetch_add(&(m_ringPtr->tail), 1, __ATOMIC_RELAXED) + m_capacity;

      std::memcpy(m_ringPtr->buf + (seq % m_capacity) * m_objSize, valPtr, m_objSize);

      uint64_t prevSeq;
      do
      {
        prevSeq = seq - 1;
      } while (!__atomic_compare_exchange(&m_ringPtr->head, &prevSeq, &seq, false, __ATOMIC_RELEASE, __ATOMIC_RELAXED));
    }

    // TODO: copyIn must not throw
    template <typename TFunc>
    void push(const TFunc& copyIn) noexcept
    {
      static_assert(noexcept(copyIn(static_cast<void*>(m_ringPtr->buf))));
      assert(isInitialized());

      uint64_t seq = __atomic_fetch_add(&(m_ringPtr->tail), 1, __ATOMIC_RELAXED) + m_capacity;

      copyIn(static_cast<void*>(m_ringPtr->buf + (seq % m_capacity) * m_objSize));

      uint64_t prevSeq;
      do
      {
        prevSeq = seq - 1;
      } while (!__atomic_compare_exchange(&m_ringPtr->head, &prevSeq, &seq, false, __ATOMIC_RELEASE, __ATOMIC_RELAXED));
    }

    Cookie startRead() const noexcept
    {
      assert(isInitialized());
      return m_ringPtr->head;
    }

    ReadStatus read(void* buf, Cookie& cookie) const noexcept
    {
      assert(isInitialized());

      uint64_t expSeq = cookie + 1;

      uint64_t head = __atomic_load_n(&m_ringPtr->head, __ATOMIC_ACQUIRE);

      if (expSeq > head)
        return ReadStatus::NO_DATA;

      std::memcpy(buf, m_ringPtr->buf + (expSeq % m_capacity) * m_objSize, m_objSize);

      if (__atomic_load_n(&m_ringPtr->tail, __ATOMIC_ACQUIRE) <= expSeq)
      {
        cookie = expSeq;
        return ReadStatus::OK;
      }
      else
      {
        cookie = head;
        return ReadStatus::TOO_SLOW;
      }
    }

    template <typename TFunc>
    ReadStatus read(Cookie& cookie, const TFunc& copyOut) const noexcept(noexcept(copyOut(nullptr)))
    {
      assert(isInitialized());

      uint64_t expSeq = cookie + 1;

      uint64_t head = __atomic_load_n(&m_ringPtr->head, __ATOMIC_ACQUIRE);

      if (expSeq > head)
        return ReadStatus::NO_DATA;

      copyOut(static_cast<void*>(m_ringPtr->buf + (expSeq % m_capacity) * m_objSize));

      if (__atomic_load_n(&m_ringPtr->tail, __ATOMIC_ACQUIRE) <= expSeq)
      {
        cookie = expSeq;
        return ReadStatus::OK;
      }
      else
      {
        cookie = head;
        return ReadStatus::TOO_SLOW;
      }
    }

  private:
    struct Ring
    {
      uint32_t objSize;
      uint32_t capacity;
      uint64_t head;
      uint64_t tail;
      char buf[];
    };

    Ring* m_ringPtr = nullptr;
    uint32_t m_objSize;
    uint32_t m_capacity;
    bool m_isMyBuffer;

    void initRingBuf(uint32_t objSize, uint32_t capacity) noexcept;
    void cleanup() noexcept;

  public:
    static constexpr auto REQUIRED_STORAGE_ALIGNMENT = alignof(Ring);
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::util
