#pragma once

#include <cassert>
#include <functional>
#include <utility>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  template <typename Key, typename T, typename Hash = std::hash<Key>, typename KeyEqual = std::equal_to<void>>
  class LPUnorderedMap
  {
  public:
    using key_type = Key;
    using mapped_type = T;
    using value_type = std::pair<Key, T>;
    using size_type = std::size_t;
    using hasher = Hash;
    using key_equal = KeyEqual;
    using reference = value_type&;
    using const_reference = const value_type&;
    using iterator = value_type*;
    using const_iterator = const value_type*;

    static const size_type MIN_BUCKET_SIZE_RATIO = 2;

    LPUnorderedMap() = default;

    explicit LPUnorderedMap(size_type minBucketCount)
    {
      // Calc bucket count
      size_type pow2 = 1;
      while (pow2 < minBucketCount)
        pow2 <<= uint32_t(1);

      m_bucketCount = pow2;

      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      m_buf.reset(reinterpret_cast<value_type*>(::operator new(sizeof(value_type) * m_bucketCount)));

      for (size_type i = 0; i < m_bucketCount; i++)
        new (&m_buf[i]) Key();
    }

    LPUnorderedMap(const LPUnorderedMap&) = delete;

    LPUnorderedMap(LPUnorderedMap&& o) noexcept
      : m_bucketCount(o.m_bucketCount), m_size(o.m_size), m_buf(std::move(o.m_buf))
    {
      o.m_bucketCount = 0;
      o.m_size = 0;
    }

    ~LPUnorderedMap() { cleanup(); }

    LPUnorderedMap& operator=(const LPUnorderedMap& o) = delete;

    LPUnorderedMap& operator=(LPUnorderedMap&& o) noexcept
    {
      cleanup();

      m_bucketCount = o.m_bucketCount;
      m_size = o.m_size;
      m_buf = std::move(o.m_buf);

      o.m_bucketCount = 0;
      o.m_size = 0;

      return *this;
    }

    void rehash(size_type minBucketCount)
    {
      minBucketCount = std::max(minBucketCount, m_size * MIN_BUCKET_SIZE_RATIO);
      LPUnorderedMap o(*this, minBucketCount);
      swap(o);
    }

    void reserve(size_type minSize)
    {
      if (m_bucketCount < minSize * MIN_BUCKET_SIZE_RATIO)
        rehash(minSize * MIN_BUCKET_SIZE_RATIO);
    }

    std::pair<iterator, bool> insert(const value_type& value) { return emplaceImpl(value.first, value.second); }

    std::pair<iterator, bool> insert(value_type&& value) { return emplaceImpl(value.first, std::move(value.second)); }

    template <typename... Args>
    std::pair<iterator, bool> emplace(Args&&... args)
    {
      return emplaceImpl(std::forward<Args>(args)...);
    }

    template <typename... Args>
    std::pair<iterator, bool> emplaceOrReplace(Args&&... args)
    {
      return emplaceOrReplaceImpl(std::forward<Args>(args)...);
    }

    iterator find(const key_type& key) { return findImpl(key); }

    template <typename K>
    iterator find(const key_type& x)
    {
      return findImpl(x);
    }

    const_iterator find(const key_type& key) const { return findImpl(key); }

    template <typename K>
    const_iterator find(const key_type& x) const
    {
      return findImpl(x);
    }

    mapped_type& operator[](const key_type& key) { return emplaceImpl(key).first->second; }

    size_type size() const { return m_size; }

    bool empty() const { return m_size == 0; }

    // NOLINTNEXTLINE(readability-identifier-naming)
    size_type max_size() const { return std::numeric_limits<size_type>::max(); }

    iterator begin() { return iterator(m_buf.get()); }

    const_iterator begin() const { return const_iterator(m_buf.get()); }

    const_iterator cbegin() const { return const_iterator(m_buf.get()); }

    iterator end() { return iterator(&m_buf[m_bucketCount]); }

    const_iterator end() const { return const_iterator(&m_buf[m_bucketCount]); }

    const_iterator cend() const { return const_iterator(&m_buf[m_bucketCount]); }

    void swap(LPUnorderedMap& o)
    {
      std::swap(m_buf, o.m_buf);
      std::swap(m_size, o.m_size);
      std::swap(m_bucketCount, o.m_bucketCount);
    }

    // NOLINTNEXTLINE(readability-identifier-naming)
    size_type bucket_count() const { return m_bucketCount; }

  private:
    struct BufDeleter
    {
      void operator()(value_type* ptr) const { ::operator delete(ptr); }
    };

    size_type m_bucketCount = 0;
    size_type m_size = 0;
    //void* m_buf = nullptr;
    std::unique_ptr<value_type[], BufDeleter> m_buf;

    LPUnorderedMap(LPUnorderedMap& o, size_type minBucketCount) : LPUnorderedMap(minBucketCount)
    {
      for (size_type i = 0; i < o.m_bucketCount; i++)
      {
        if (o.m_buf[i].first)
          insert(std::move(o.m_buf[i]));
      }
    }

    template <typename K, typename... Args>
    std::pair<iterator, bool> emplaceImpl(const K& key, Args&&... args)
    {
      assert(bool(key));
      reserve(m_size + 1);

      for (size_type i = keyToIndex(key);; i = nextIndex(i))
      {
        if (!(bool(m_buf[i].first)))
        {
          m_buf[i].first = key;
          new (&(m_buf[i].second)) mapped_type(std::forward<Args>(args)...);
          m_size++;
          return {iterator(&m_buf[i]), true};
        }
        else if (key_equal()(m_buf[i].first, key))
        {
          return {iterator(&m_buf[i]), false};
        }
      }
    }

    template <typename K, typename... Args>
    std::pair<iterator, bool> emplaceOrReplaceImpl(const K& key, Args&&... args)
    {
      assert(bool(key));

      reserve(m_size + 1);

      for (size_type i = keyToIndex(key);; i = nextIndex(i))
      {
        if (!(m_buf[i].first))
        {
          m_buf[i].first = key;
          new (&(m_buf[i].second)) mapped_type(std::forward<Args>(args)...);
          m_size++;
          return {iterator(&m_buf[i]), true};
        }
        else if (key_equal()(m_buf[i].first, key))
        {
          m_buf[i].second.~mapped_type();
          new (&(m_buf[i].second)) mapped_type(std::forward<Args>(args)...);
          return {iterator(&m_buf[i]), false};
        }
      }
    }

    template <typename K>
    iterator findImpl(const K& key)
    {
      assert(bool(key));

      if (__builtin_expect(!m_bucketCount, 0))
        return end();

      for (size_type i = keyToIndex(key);; i = nextIndex(i))
      {
        if (key_equal()(m_buf[i].first, key))
          return iterator(&m_buf[i]);

        if (!m_buf[i].first)
          return end();
      }
    }

    template <typename K>
    const_iterator findImpl(const K& key) const
    {
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
      return const_cast<LPUnorderedMap*>(this)->findImpl(key);
    }

    template <typename K>
    size_type keyToIndex(const K& key) const
    {
      return hasher()(key) & (m_bucketCount - 1);
    }

    size_type nextIndex(size_type i) const { return (i + 1) & (m_bucketCount - 1); }

    void cleanup()
    {
      for (size_type i = 0; i < m_bucketCount; i++)
      {
        if (m_buf[i].first)
          m_buf[i].second.~mapped_type();

        m_buf[i].first.~key_type();
      }
    }
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::util
