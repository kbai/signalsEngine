#pragma once

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <type_traits>

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define muse2_util_MemVectorOnStack(T, capacity)                                                                       \
  ::muse2::util::MemVector<T>(__builtin_alloca_with_align((capacity) * sizeof(T), alignof(T) * 8), capacity);

namespace muse2::util
{

  template <typename T>
  class MemVector
  {
  public:
    using value_type = T;
    using size_type = std::size_t;
    using difference_type = std::ptrdiff_t;
    using reference = value_type&;
    using const_reference = const value_type&;
    using pointer = value_type*;
    using const_pointer = const value_type*;
    using iterator = T*;
    using const_iterator = const T*;

    MemVector() { deinitialize(); }

    MemVector(void* mem, size_type capacity) noexcept
      : m_capacity(capacity),
        m_size(0),
        m_arr(reinterpret_cast<T*>(mem)) // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    {}

    MemVector(const MemVector&) = delete;

    MemVector(MemVector&& o) noexcept : m_capacity(o.m_capacity), m_size(o.m_size), m_arr(o.m_arr) { o.deinitialize(); }

    ~MemVector() noexcept(std::is_nothrow_destructible_v<value_type>)
    {
      for (auto i = m_size; i != 0; --i)
        m_arr[i - 1].~value_type();
    }

    MemVector& operator=(const MemVector&) = delete;

    MemVector& operator=(MemVector&& o) noexcept(std::is_nothrow_destructible_v<value_type>)
    {
      if (this != &o)
      {
        this->~MemVector();
        m_capacity = o.m_capacity;
        m_size = o.m_size;
        m_arr = o.m_arr;
        o.deinitialize();
      }

      return *this;
    }

    bool isInitialized() const { return m_arr != nullptr; }

    size_type size() const { return m_size; }
    bool empty() const { return m_size == 0; }
    size_type capacity() const { return m_capacity; }

    iterator begin() { return m_arr + 0; }
    iterator end() { return m_arr + m_size; }
    const_iterator begin() const { return m_arr + 0; }
    const_iterator end() const { return m_arr + m_size; }
    const_iterator cbegin() const { return m_arr + 0; }
    const_iterator cend() const { return m_arr + m_size; }

    void pushBack(const value_type& v) noexcept(std::is_nothrow_copy_constructible_v<value_type>)
    {
      assert(m_size != m_capacity);
      new (m_arr + m_size) value_type(v);
      ++m_size;
    }

    void pushBack(value_type&& v) noexcept(std::is_nothrow_move_constructible_v<value_type>)
    {
      assert(m_size != m_capacity);
      new (m_arr + m_size) value_type(std::move(v));
      ++m_size;
    }

    void popBack() noexcept(std::is_nothrow_destructible_v<value_type>)
    {
      assert(m_size != 0);
      --m_size;
      m_arr[m_size].~value_type();
    }

  private:
    size_type m_capacity;
    size_type m_size;
    T* m_arr;

    void deinitialize()
    {
      m_capacity = 0;
      m_size = 0;
      m_arr = nullptr;
    }
  };

