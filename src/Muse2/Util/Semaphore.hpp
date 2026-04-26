#pragma once

#include <atomic>
#include <limits>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  template <typename T>
  class Semaphore
  {
  public:
    explicit Semaphore(T count) : m_count(count) {}

    Semaphore() = default;

    ~Semaphore() = default;
    Semaphore(const Semaphore&) = delete;
    Semaphore(Semaphore&&) = delete;
    Semaphore& operator=(const Semaphore&) = delete;

    // for optimization, not thread safe, use with non-initialized semaphore only
    Semaphore& operator=(Semaphore&& o) noexcept
    {
      assert(m_count == UNDEFINED_COUNT);
      m_count.store(o.m_count.load());
      o.m_count = UNDEFINED_COUNT;
      return *this;
    }

    void acquire() __attribute__((always_inline))
    {
      while (not tryAcquire())
        __asm volatile("pause" ::: "memory"); // NOLINT(hicpp-no-assembler)
    }

    bool tryAcquire() __attribute__((always_inline))
    {
      auto count = m_count.load();
      if (count)
        return m_count.compare_exchange_strong(count, count - 1);
      else
        return false;
    }

    void release() __attribute__((always_inline)) { ++m_count; }

  private:
    static constexpr T UNDEFINED_COUNT = std::numeric_limits<T>::max();
    static_assert(std::is_integral<T>()); // NOLINT(bugprone-throw-keyword-missing)

    std::atomic<T> m_count = UNDEFINED_COUNT;
  };

  //------------------------------------------------------------------------------------------------------------------//
} // namespace muse2::util
