#pragma once

#include <cstdint>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  class SpinMutex
  {
  public:
    SpinMutex() = default;
    ~SpinMutex() = default;
    SpinMutex(const SpinMutex&) = delete;
    SpinMutex(SpinMutex&&) = delete;

    SpinMutex& operator=(const SpinMutex&) = delete;
    SpinMutex& operator=(SpinMutex&&) = delete;

    void lock() __attribute__((always_inline))
    {
      while (__atomic_exchange_n(&m_locked, 1, __ATOMIC_ACQUIRE))
        __asm volatile("pause" ::: "memory"); // NOLINT(hicpp-no-assembler)
    }

    bool try_lock() __attribute__((always_inline)) // NOLINT(readability-identifier-naming)
    {
      return !__atomic_exchange_n(&m_locked, 1, __ATOMIC_ACQUIRE);
    }

    void unlock() __attribute__((always_inline)) { __atomic_store_n(&m_locked, 0, __ATOMIC_RELEASE); }

  private:
    int8_t m_locked = 0;
  };

  //------------------------------------------------------------------------------------------------------------------//

  class SpecSpinMutex
  {
  public:
#if __clang__
    // Clang does not the Hardware-Lock-Elision(HLE) flags__ATOMIC_HLE_ACQUIRE and __ATOMIC_HLE_ACQUIRE defined.
    // For Clang setting to 0 implying not using HLE
    // Therefore for Clang SpecSpinMutex and SpinMutex are equivalent.
    static constexpr auto ATOMIC_HLE_ACQUIRE = 0;
    static constexpr auto ATOMIC_HLE_RELEASE = 0;
#else
    static constexpr auto ATOMIC_HLE_ACQUIRE = __ATOMIC_HLE_ACQUIRE;
    static constexpr auto ATOMIC_HLE_RELEASE = __ATOMIC_HLE_RELEASE;
#endif

    SpecSpinMutex() = default;
    ~SpecSpinMutex() = default;
    SpecSpinMutex(const SpecSpinMutex&) = delete;
    SpecSpinMutex(SpecSpinMutex&&) = delete;

    SpecSpinMutex& operator=(const SpecSpinMutex&) = delete;
    SpecSpinMutex& operator=(SpecSpinMutex&&) = delete;

    void lock() __attribute__((always_inline))
    {
      while (__atomic_exchange_n(&m_locked, 1, __ATOMIC_ACQUIRE | ATOMIC_HLE_ACQUIRE)) // NOLINT
        __asm volatile("pause" ::: "memory");                                          // NOLINT(hicpp-no-assembler)
    }

    bool try_lock() __attribute__((always_inline)) // NOLINT(readability-identifier-naming)
    {
      return !__atomic_exchange_n(&m_locked, 1, __ATOMIC_ACQUIRE | ATOMIC_HLE_ACQUIRE); // NOLINT
    }

    void unlock() __attribute__((always_inline))
    {
      __atomic_store_n(&m_locked, 0, __ATOMIC_RELEASE | ATOMIC_HLE_RELEASE); // NOLINT
    }

  private:
    alignas(64) int8_t m_locked = 0;
  };

  //------------------------------------------------------------------------------------------------------------------//

  class NoOpMutex
  {
  public:
    NoOpMutex() = default;
    ~NoOpMutex() = default;
    NoOpMutex(const NoOpMutex&) = delete;
    NoOpMutex(NoOpMutex&&) = delete;

    NoOpMutex& operator=(const NoOpMutex&) = delete;
    NoOpMutex& operator=(NoOpMutex&&) = delete;

    void lock() {}
    bool try_lock() { return true; } // NOLINT(readability-identifier-naming)
    void unlock() {}
  };

  //------------------------------------------------------------------------------------------------------------------//
} // namespace muse2::util
