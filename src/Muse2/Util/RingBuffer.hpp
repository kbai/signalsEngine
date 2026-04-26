#pragma once

#include "Opt.hpp"
#include "Semaphore.hpp"
#include "SpinMutex.hpp"
#include <cassert>
#include <condition_variable>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

namespace muse2::util
{
  enum class RBReadStatus
  {
    OK,
    NO_DATA,
    TOO_SLOW,
    ERROR
  };

  /**
   * Non-blocking destructive read ring buffer. Values are popped out of the buffer when read, so each value can be
   * read only once.
   */
  template <typename T>
  class NonBlockingRingBuffer
  {
  public:
    using ValueType = T;

    NonBlockingRingBuffer() = default;

    explicit NonBlockingRingBuffer(uint64_t capacity) : m_ring(capacity) {}

    NonBlockingRingBuffer(const NonBlockingRingBuffer& o) = delete;

    NonBlockingRingBuffer(NonBlockingRingBuffer&& o) = delete;

    ~NonBlockingRingBuffer() = default;

    NonBlockingRingBuffer& operator=(const NonBlockingRingBuffer& o) = delete;

    NonBlockingRingBuffer& operator=(NonBlockingRingBuffer&& o) noexcept
    {
      assert(m_ring.empty());
      assert(o.m_head == 0);

      m_head = o.m_head;
      m_tail = o.m_tail;
      m_ring = std::move(o.m_ring);

      return *this;
    }

    void push(const ValueType& t)
    {
      std::unique_lock lock(m_mutex);
      m_ring[m_head % m_ring.size()] = t;
      ++m_head;
    }

    void push(ValueType&& t)
    {
      std::unique_lock lock(m_mutex);
      m_ring[m_head % m_ring.size()] = std::move(t);
      ++m_head;
    }

    template <typename... Args>
    void emplace(Args&&... args)
    {
      std::unique_lock lock(m_mutex);
      m_ring[m_head % m_ring.size()].~ValueType();
      new (&m_ring[m_head % m_ring.size()]) ValueType(std::forward<Args>(args)...);
      ++m_head;
    }

    // Moves ValueType out of ring buffer
    RBReadStatus pop(ValueType& t)
    {
      std::unique_lock lock(m_mutex);

      if (_unlikely(m_head == m_tail))
        return RBReadStatus::NO_DATA;

      if (_likely(m_head - m_tail <= m_ring.size()))
      {
        t = std::move(m_ring[m_tail % m_ring.size()]);
        ++m_tail;
        return RBReadStatus::OK;
      }
      else
      {
        m_tail = m_head - 1;
        return RBReadStatus::TOO_SLOW;
      }
    }

  private:
    volatile uint64_t m_head = 0; // about to write
    uint64_t m_tail = 0;
    util::SpinMutex m_mutex;
    std::vector<ValueType> m_ring;
  };

  /**
   * Non-blocking non-destructive read ring buffer. Each element can be read multiple times.
   */
  template <typename T>
  class NonBlockingMultipleReadRingBuffer
  {
  public:
    using ValueType = T;

    NonBlockingMultipleReadRingBuffer() = default;

    explicit NonBlockingMultipleReadRingBuffer(uint64_t capacity) : m_ring(capacity) {}

    NonBlockingMultipleReadRingBuffer(const NonBlockingMultipleReadRingBuffer& o) = delete;

    NonBlockingMultipleReadRingBuffer(NonBlockingMultipleReadRingBuffer&& o) = delete;

    ~NonBlockingMultipleReadRingBuffer() = default;

    NonBlockingMultipleReadRingBuffer& operator=(const NonBlockingMultipleReadRingBuffer& o) = delete;

    NonBlockingMultipleReadRingBuffer& operator=(NonBlockingMultipleReadRingBuffer&& o) noexcept
    {
      assert(m_ring.empty());
      assert(o.m_head == 0);

      m_head = o.m_head;
      m_ring = std::move(o.m_ring);

      return *this;
    }

    void push(const ValueType& t)
    {
      std::unique_lock lock(m_mutex);
      m_ring[m_head % m_ring.size()] = t;
      ++m_head;
    }

    void push(ValueType&& t)
    {
      std::unique_lock lock(m_mutex);
      m_ring[m_head % m_ring.size()] = std::move(t);
      ++m_head;
    }

    template <typename... Args>
    void emplace(Args&&... args)
    {
      std::unique_lock lock(m_mutex);
      m_ring[m_head % m_ring.size()].~ValueType();
      new (&m_ring[m_head % m_ring.size()]) ValueType(std::forward<Args>(args)...);
      ++m_head;
    }

    uint64_t startRead() const
    {
      std::unique_lock lock(m_mutex);
      return m_head;
    }

    // Copies ValueType out of ring buffer
    RBReadStatus read(uint64_t& seq, ValueType& t)
    {
      std::unique_lock lock(m_mutex);

      if (_unlikely(m_head == seq))
        return RBReadStatus::NO_DATA;

      if (_likely(m_head - seq <= m_ring.size()))
      {
        t = m_ring[seq % m_ring.size()];
        ++seq;
        return RBReadStatus::OK;
      }
      else
      {
        seq = m_head - 1;
        return RBReadStatus::TOO_SLOW;
      }
    }

  private:
    volatile uint64_t m_head = 0; // about to write
    mutable util::SpinMutex m_mutex;
    std::vector<ValueType> m_ring;
  };

  /**
   * Blocking destructive read ring buffer. Values are popped out of the ring buffer upon read, so each value can be
   * read only once.
   *
   * @tparam T The value type.
   * @tparam TWriteMitex The writers mutex. Set to `muse2::util::NoOpMutex is there is only one writer.
   * @tparam TReadMutex The readers mutex. Set to `muse2::util::NoOpMutex is there is only one reader.
   */
  template <typename T, typename TWriteMutex = util::SpinMutex, typename TReadMutex = util::SpinMutex>
  class BlockingRingBuffer
  {
  public:
    using ValueType = T;

    BlockingRingBuffer() = default;

    explicit BlockingRingBuffer(uint64_t capacity) : m_empty(capacity), m_full(0), m_ring(capacity) {}

    BlockingRingBuffer(const BlockingRingBuffer& o) = delete;

    BlockingRingBuffer(BlockingRingBuffer&& o) = delete;

    ~BlockingRingBuffer() = default;

    BlockingRingBuffer& operator=(const BlockingRingBuffer& o) = delete;

    // for optimization, not thread safe, use with non-initialized RB only
    BlockingRingBuffer& operator=(BlockingRingBuffer&& o) noexcept
    {
      assert(m_ring.empty());
      assert(o.m_head == 0);
      assert(o.m_tail == 0);

      m_ring = std::move(o.m_ring);
      m_empty = std::move(o.m_empty);
      m_full = std::move(o.m_full);

      return *this;
    }

    void push(const ValueType& t)
    {
      m_empty.acquire();
      {
        std::unique_lock lock(m_writeMutex);

        m_ring[m_head % m_ring.size()] = t;
        ++m_head;
      }
      m_full.release();
    }

    void push(ValueType&& t)
    {
      m_empty.acquire();
      {
        std::unique_lock lock(m_writeMutex);

        m_ring[m_head % m_ring.size()] = std::move(t);
        ++m_head;
      }
      m_full.release();
    }

    template <typename... Args>
    void emplace(Args&&... args)
    {
      m_empty.acquire();
      {
        std::unique_lock lock(m_writeMutex);
        m_ring[m_head % m_ring.size()].~ValueType();
        new (&m_ring[m_head % m_ring.size()]) ValueType(std::forward<Args>(args)...);
        ++m_head;
      }
      m_full.release();
    }

    // Moves object out of ring buffer
    RBReadStatus pop(ValueType& t)
    {
      if (m_full.tryAcquire())
      {
        std::unique_lock lock(m_readMutex);

        t = std::move(m_ring[m_tail % m_ring.size()]);
        ++m_tail;
        m_empty.release();
        return RBReadStatus::OK;
      }
      else
      {
        return RBReadStatus::NO_DATA;
      }
    }

  private:
    volatile uint64_t m_head = 0; // about to write
    volatile uint64_t m_tail = 0;
    TWriteMutex m_writeMutex;
    TReadMutex m_readMutex;
    util::Semaphore<int32_t> m_empty;
    util::Semaphore<int32_t> m_full;

    std::vector<ValueType> m_ring;
  };

} // end namespace muse2::util
