#pragma once

#include <Muse2/Common/Exception.hpp>
#include <Muse2/Util/Opt.hpp>

#include <cstdlib>
#include <memory>
#include <utility>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  /*
   * Multiple writers, one reader ring buffer.
   */
  template <typename T>
  class LookbackBuffer
  {
  public:
    LookbackBuffer() = default;

    explicit LookbackBuffer(uint32_t capacity) : m_capacity(capacity), m_head(capacity), m_ring(new T[capacity]) {}

    LookbackBuffer(const LookbackBuffer& lb) = delete;

    LookbackBuffer(LookbackBuffer&& lb) noexcept
      : m_capacity(lb.m_capacity), m_head(lb.m_head), m_ring(std::move(lb.m_ring))
    {}

    LookbackBuffer& operator=(const LookbackBuffer& lb) = delete;

    LookbackBuffer& operator=(LookbackBuffer&& lb) noexcept
    {
      m_ring = std::move(lb.m_ring);
      m_capacity = lb.m_capacity;
      m_head = lb.m_head;

      return *this;
    }

    ~LookbackBuffer() = default;

    void initialize(uint32_t capacity)
    {
      if (!m_ring)
      {
        std::scoped_lock lock(m_mutex);

        if (!m_ring)
        {
          m_ring.reset(new T[capacity]);

          m_capacity = capacity;
          m_head = capacity;
        }
      }
    }

    operator bool() const { return m_ring != nullptr; } // NOLINT(google-explicit-constructor)

    uint32_t getCapacity() const { return m_capacity; }

    void push(const T& t)
    {
      assert(m_ring);
      std::scoped_lock lock(m_mutex);
      m_ring[m_head % m_capacity] = t;
      ++m_head;
    }

    void push(T&& t)
    {
      assert(m_ring);
      std::scoped_lock lock(m_mutex);
      m_ring[m_head % m_capacity] = std::move(t);
      ++m_head;
    }

    T read(uint32_t lookback = 0) const
    {
      assert(m_ring);

      std::scoped_lock lock(m_mutex);

      if (_likely(lookback < m_capacity))
        return m_ring[(m_head - 1 - lookback) % m_capacity];
      else
        return T();
      //throw RuntimeException("Exceeded look-back window.");
    }

    // v - must be an array with initialized elements
    template <typename TForwardItr>
    void readMany(uint32_t lookback, TForwardItr itr) const
    {
      assert(m_ring);

      uint32_t c = std::min(lookback, m_capacity);

      std::scoped_lock lock(m_mutex);

      for (uint32_t i = 0; i < c; i++)
        *(itr + i) = m_ring[(m_head - 1 - i) % m_capacity];
    }

  private:
    uint32_t m_capacity;
    uint32_t m_head; // about to write
    mutable util::SpinMutex m_mutex;
    //gsl::owner<T*> m_ring = nullptr;
    std::unique_ptr<T[]> m_ring;
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::util
