#pragma once

#include "SpinMutex.hpp"

#include <cassert>
#include <cstdint>
#include <mutex>
#include <unordered_map>

namespace muse2::util
{

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TIndex, typename TKey>
  class KeyIndexMap
  {

    static_assert(std::numeric_limits<TIndex>::is_integer);

  public:
    static std::size_t calcRequiredMemSize(TIndex capacity) noexcept
    {
      return sizeof(Storage) + capacity * sizeof(TKey);
    }

    KeyIndexMap() = default;

    /**
     * Initialize new KeyIndex
     * @param mem - buffer to store key index. Must be of size that is returned by getRequiredMemSize().
     *              If nullptr is passed buffer will be allocated internally.
     * @param capacity - capacity.
     */
    KeyIndexMap(void* mem, TIndex capacity) noexcept
    {
      if (mem)
      {
        m_storagePtr = reinterpret_cast<Storage*>(mem); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
        m_ownStorage = false;
      }
      else
      {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        m_storagePtr = reinterpret_cast<Storage*>(::operator new(calcRequiredMemSize(capacity)));
        m_ownStorage = true;
      }

      m_storagePtr->capacity = capacity;
      __atomic_store_n(&m_storagePtr->size, 0, __ATOMIC_RELEASE);
    }

    /**
     * Attach to supplied buffer.
     *
     * @param mem - initialized buffer (must not be nullptr)
     */
    explicit KeyIndexMap(void* mem)
      : m_storagePtr(reinterpret_cast<Storage*>(mem)), // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
        m_ownStorage(false)
    {
      assert(mem);
    }

    KeyIndexMap(const KeyIndexMap& o) = delete;
    KeyIndexMap(KeyIndexMap&& o) noexcept
      : m_storagePtr(o.m_storagePtr), m_ownStorage(o.m_ownStorage), m_keyIndexMap(std::move(o.m_keyIndexMap))
    {
      o.m_storagePtr = nullptr;
    }

    KeyIndexMap& operator=(const KeyIndexMap& o) = delete;

    KeyIndexMap& operator=(KeyIndexMap&& o) noexcept
    {
      cleanup();

      m_storagePtr = o.m_storagePtr;
      m_ownStorage = o.m_ownStorage;
      m_keyIndexMap = std::move(o.m_keyIndexMap);

      o.m_storagePtr = nullptr;

      return *this;
    }

    ~KeyIndexMap() noexcept { cleanup(); }

    bool isInitialized() const noexcept { return m_storagePtr != nullptr; }

    TIndex getCapacity() const noexcept
    {
      assert(m_storagePtr);
      return m_storagePtr->capacity;
    }

    TIndex getSize() const noexcept
    {
      assert(m_storagePtr);
      return __atomic_load_n(&m_storagePtr->size, __ATOMIC_RELAXED);
    }

    const TKey& getKey(TIndex index) const noexcept
    {
      assert(m_storagePtr);
      assert(index < __atomic_load_n(&m_storagePtr->size, __ATOMIC_ACQUIRE));
      return m_storagePtr->keys[index];
    }

    bool hasKey(const TKey& key) const noexcept
    {
      assert(m_storagePtr);

      std::scoped_lock lock(m_mapMutex); // TODO: use rw mutex?

      topOffCache();

      return m_keyIndexMap.find(key) != m_keyIndexMap.end();
    }

    TIndex getIndex(const TKey& key)
    {
      assert(m_storagePtr);

      std::scoped_lock lock(m_mapMutex); // TODO: use rw mutex?

      auto size = topOffCache();

      auto itr = m_keyIndexMap.find(key);

      if (itr != m_keyIndexMap.end())
      {
        return itr->second;
      }
      else
      {
        if (size >= m_storagePtr->capacity)
          throw std::runtime_error("At capacity.");

        m_keyIndexMap.emplace(key, size);

        new (m_storagePtr->keys + size) TKey(key);

        __atomic_add_fetch(&m_storagePtr->size, 1, __ATOMIC_RELEASE);

        return size;
      }
    }

    template <typename... TArgs>
    std::enable_if_t<(sizeof...(TArgs) > 1), TIndex> getIndex(TArgs&&... args)
    {
      return getIndex(TKey(std::forward<TArgs>(args)...));
    }

    TIndex lookupIndex(const TKey& key) const
    {
      assert(m_storagePtr);

      std::scoped_lock lock(m_mapMutex); // TODO: use rw mutex?

      topOffCache();

      auto itr = m_keyIndexMap.find(key);

      if (itr != m_keyIndexMap.end())
        return itr->second;
      else
        throw std::runtime_error("No such key.");
    }

  private:
    struct Storage
    {
      TIndex capacity;
      TIndex size;
      TKey keys[];
    };

    Storage* m_storagePtr = nullptr;
    bool m_ownStorage;
    mutable std::unordered_map<TKey, TIndex> m_keyIndexMap;
    mutable util::SpinMutex m_mapMutex;

    TIndex topOffCache() const noexcept
    {
      auto size = __atomic_load_n(&m_storagePtr->size, __ATOMIC_ACQUIRE);

      if (static_cast<TIndex>(m_keyIndexMap.size()) < size)
      {
        for (TIndex i = m_keyIndexMap.size(); i < size; i++)
          m_keyIndexMap.emplace(m_storagePtr->keys[i], i);
      }

      return size;
    }

    void cleanup() noexcept
    {
      if (m_storagePtr && m_ownStorage)
      {
        ::operator delete(m_storagePtr);
        m_storagePtr = nullptr;
      }
    }

  public:
    static constexpr auto REQUIRED_STORAGE_ALIGNENT = alignof(Storage);
  };

  //------------------------------------------------------------------------------------------------------------------//
} // namespace muse2::util
