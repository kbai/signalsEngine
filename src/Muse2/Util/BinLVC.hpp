#pragma once

#include "ShmemTypes.hpp"

#include <Muse2/Util/Misc.hpp>

#include <cassert>
#include <cstddef>
#include <cstdint>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  template <std::size_t OBJ_ALIGNMENT = 1>
  class BinLVC
  {
  public:
    using Index = uint32_t;

  private:
    struct Element
    {
      uint32_t lsec;
      uint8_t filled;
      alignas(OBJ_ALIGNMENT) std::byte obj[];
    };

    struct Storage
    {
      Index capacity;
      uint32_t objSize;
      alignas(Element) std::byte elementsMem[];
    };

  public:
    static constexpr auto REQUIRED_STORAGE_ALIGNENT = alignof(Storage);

    static std::size_t calcRequiredMemSize(Index capacity, uint32_t maxObjSize)
    {
      return sizeof(Storage) + calcElementSize(maxObjSize) * capacity;
    }

    class WriteHandle
    {
    public:
      WriteHandle() noexcept = default;
      WriteHandle(const WriteHandle&) = default;
      WriteHandle(WriteHandle&&) noexcept = default;
      ~WriteHandle() = default;

      WriteHandle& operator=(const WriteHandle&) = default;
      WriteHandle& operator=(WriteHandle&&) noexcept = default;

      void lock() { __atomic_add_fetch(&m_elemPtr->lsec, 1, __ATOMIC_ACQUIRE); }

      void unlock() { __atomic_add_fetch(&m_elemPtr->lsec, 1, __ATOMIC_RELEASE); }

      void* getObjMem() { return m_elemPtr->obj; }
      const void* getObjMem() const { return m_elemPtr->obj; }

      bool getFilled() const { return m_elemPtr->filled; }

      void setFilled(bool filled) { m_elemPtr->filled = filled; }

      operator bool() const { return m_elemPtr != nullptr; } // NOLINT(google-explicit-constructor)

    protected:
      explicit WriteHandle(Element* elemPtr) : m_elemPtr(elemPtr) {}

      Element* m_elemPtr = nullptr;

      friend class BinLVC;
    };

    BinLVC() = default;

    BinLVC(Local, Index capacity, uint32_t maxObjSize) noexcept : m_elemSize(calcElementSize(maxObjSize))
    {
      assert(capacity);
      assert(maxObjSize);

      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      m_storagePtr = reinterpret_cast<Storage*>(::operator new(calcRequiredMemSize(capacity, maxObjSize)));
      m_ownStorage = true;

      initializeStorage(capacity, maxObjSize);
    }

    BinLVC(SharedNew, void* mem, Index capacity, uint32_t maxObjSize) noexcept : m_elemSize(calcElementSize(maxObjSize))
    {
      assert(mem);
      assert(capacity);
      assert(maxObjSize);

      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      m_storagePtr = reinterpret_cast<Storage*>(mem);
      m_ownStorage = false;

      initializeStorage(capacity, maxObjSize);
    }

    /**
     *
     * @param mem
     * @param capacity
     * @param maxObjSize Maximum expected object size. Will not be checked if 0 is passed.
     * @param checkExactObjSize
     */
    BinLVC(SharedResume, void* mem, Index capacity, uint32_t maxObjSize, bool checkExactObjSize = false)
    {
      assert(mem);
      assert(capacity);

      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      m_storagePtr = reinterpret_cast<Storage*>(mem);
      m_ownStorage = false;

      if (m_storagePtr->capacity != capacity)
        throw std::runtime_error("Insufficient capacity.");

      if (maxObjSize
          && ((!checkExactObjSize && m_storagePtr->objSize < maxObjSize)
              || (checkExactObjSize && m_storagePtr->objSize != maxObjSize)))
        throw std::runtime_error("Insufficient object size.");

      m_elemSize = calcElementSize(m_storagePtr->objSize);

      storageSanityCheck();
    }

    BinLVC(SharedAttach, void* mem) noexcept
    {
      assert(mem);

      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      m_storagePtr = reinterpret_cast<Storage*>(mem);
      m_ownStorage = false;
      m_elemSize = calcElementSize(m_storagePtr->objSize);
    }

    BinLVC(const BinLVC& o) = delete;

    BinLVC(BinLVC&& o) noexcept : m_storagePtr(o.m_storagePtr), m_ownStorage(o.m_ownStorage), m_elemSize(o.m_elemSize)
    {
      o.m_storagePtr = nullptr;
    }

    ~BinLVC() { cleanup(); }

    BinLVC& operator=(const BinLVC& o) = delete;

    BinLVC& operator=(BinLVC&& o) noexcept
    {
      cleanup();

      m_storagePtr = o.m_storagePtr;
      m_ownStorage = o.m_ownStorage;
      m_elemSize = o.m_elemSize;

      o.m_storagePtr = nullptr;

      return *this;
    }

    bool isInitialized() const noexcept { return m_storagePtr; }

    Index getCapacity() const noexcept
    {
      assert(m_storagePtr);
      return m_storagePtr->capacity;
    }

    uint32_t getObjSize() const noexcept
    {
      assert(m_storagePtr);
      return calcObjSize(m_elemSize);
    }

    WriteHandle getWriteHandle(Index index) noexcept { return WriteHandle(getElement(index)); }

    void clear(Index index) noexcept
    {
      assert(m_storagePtr);

      auto elemPtr = getElement(index);
      __atomic_add_fetch(&elemPtr->lsec, 1, __ATOMIC_ACQUIRE);
      elemPtr->filled = 0;
      __atomic_add_fetch(&elemPtr->lsec, 1, __ATOMIC_RELEASE);
    }

    // TODO: Not thread safe!
    template <typename TFunc>
    void write(Index index, const TFunc& copyIn) noexcept
    {
      assert(m_storagePtr);

      auto elemPtr = getElement(index);

      __atomic_add_fetch(&elemPtr->lsec, 1, __ATOMIC_ACQUIRE);
      static_assert(noexcept(copyIn(elemPtr->obj)));
      elemPtr->filled = copyIn(elemPtr->obj);
      __atomic_add_fetch(&elemPtr->lsec, 1, __ATOMIC_RELEASE);
    }

    bool read(Index index, void* mem) const noexcept
    {
      assert(m_storagePtr);

      auto elemPtr = getElement(index);

      uint32_t r1, r2;

      do
      {
        do
        {
          r1 = __atomic_load_n(&elemPtr->lsec, __ATOMIC_ACQUIRE);
        } while (r1 & uint32_t(1));

        if (!__atomic_load_n(&elemPtr->filled, __ATOMIC_RELAXED))
          return false;

        std::memcpy(mem, elemPtr->obj, calcObjSize(m_elemSize)); // TODO: should not use memcpy

        r2 = __atomic_load_n(&elemPtr->lsec, __ATOMIC_ACQUIRE);
      } while (r1 != r2); // TODO: protect against infinite loop

      return true;
    }

    template <typename TFunc>
    bool read(Index index, const TFunc& copyOut) const noexcept(
        noexcept(copyOut(reinterpret_cast<std::byte*>(0)))) // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    {
      auto elemPtr = getElement(index);

      uint32_t r1, r2;

      do
      {
        do
        {
          r1 = __atomic_load_n(&elemPtr->lsec, __ATOMIC_ACQUIRE);
        } while (r1 & uint32_t(1));

        if (!__atomic_load_n(&elemPtr->filled, __ATOMIC_RELAXED))
          return false;

        copyOut(elemPtr->obj);

        r2 = __atomic_load_n(&elemPtr->lsec, __ATOMIC_ACQUIRE);
      } while (r1 != r2); // TODO: protect against infinite loop

      return true;
    }

    void* getObjMem(Index index) noexcept { return getElement(index)->obj; }

    const void* getObjMem(Index index) const noexcept { return getElement(index)->obj; }

  private:
    static uint32_t calcElementSize(uint32_t maxObjSize) noexcept
    {
      return util::align(sizeof(Element) + maxObjSize, alignof(Element));
    }

    static uint32_t calcObjSize(uint32_t elemSize) noexcept { return elemSize - sizeof(Element); }

    Storage* m_storagePtr = nullptr;
    bool m_ownStorage;
    uint32_t m_elemSize;

    Element* getElement(Index index) noexcept
    {
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      return reinterpret_cast<Element*>(m_storagePtr->elementsMem + index * m_elemSize);
    }

    const Element* getElement(Index index) const noexcept
    {
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      return reinterpret_cast<const Element*>(m_storagePtr->elementsMem + index * m_elemSize);
    }

    void initializeStorage(Index capacity, uint32_t maxObjSize) noexcept
    {
      assert(m_storagePtr);

      std::memset(m_storagePtr, 0, calcRequiredMemSize(capacity, maxObjSize));

      m_storagePtr->capacity = capacity;
      m_storagePtr->objSize = maxObjSize;
    }

    void storageSanityCheck() noexcept
    {
      auto capacity = m_storagePtr->capacity;

      // Check that all lsec are in "unlocked" state.
      for (Index i = 0; i < capacity; i++)
      {
        auto elemPtr = getElement(i);
        if (elemPtr->lsec & uint32_t(1))
        {
          elemPtr->filled = false;
          __atomic_add_fetch(&elemPtr->lsec, 1, __ATOMIC_RELEASE);
        }
      }
    }

    void cleanup() noexcept
    {
      if (m_storagePtr && m_ownStorage)
      {
        ::operator delete(m_storagePtr);
        m_storagePtr = nullptr;
      }
    }
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::util
