#pragma once

#include "Opt.hpp"
#include "SpinMutex.hpp"

#include <atomic>
#include <cassert>
#include <cstddef>
#include <iostream>
#include <list>
#include <memory>
#include <mutex>

//#define MUSE2_LOCKLESS_ALLOC

namespace muse2::util::arena
{
  //------------------------------------------------------------------------------------------------------------------//



#ifdef MUSE2_LOCKLESS_ALLOC

  template <std::size_t OBJ_ALIGN>
  class ArenaMem
  {
  public:
    static constexpr std::size_t DEFAULT_SLOTS_IN_BLOCK = 100000; // TODO: reserve

    ArenaMem() = default;

    explicit ArenaMem(std::size_t objSize, std::size_t slotsInBlock = DEFAULT_SLOTS_IN_BLOCK)
      : m_slotSize(calcSlotSize(objSize)), m_slotsInBlock(slotsInBlock)
    {
      assert(m_slotSize);     // NOLINT
      assert(m_slotsInBlock); // NOLINT
    }

    ArenaMem(const ArenaMem&) = delete;

    ArenaMem(ArenaMem&& o) noexcept
      : m_slotSize(o.m_slotSize),
        m_slotsInBlock(o.m_slotsInBlock),
        m_memBlocks(std::move(o.m_memBlocks)),
        m_head(o.m_head.load())
    {
      o.m_slotSize = 0;
      o.m_slotsInBlock = 0;
      o.m_head = nullptr;
    }

    ~ArenaMem() = default;

    ArenaMem& operator=(const ArenaMem&) = delete;

    ArenaMem& operator=(ArenaMem&& o) noexcept
    {
      assert(m_slotSize == 0);

      m_slotSize = o.m_slotSize;
      o.m_slotSize = 0;

      m_slotsInBlock = o.m_slotsInBlock;
      o.m_slotsInBlock = 0;

      m_memBlocks = std::move(o.m_memBlocks);

      m_head = o.m_head.load();
      o.m_head = nullptr;

      return *this;
    }

    void reserve()
    {
      assert(isInitialized());

      if (m_head == nullptr)
        addBlock();
    }

    void* allocate()
    {
      assert(isInitialized());
      return allocMemSlot()->obj;
    }

    static void deallocate(void* s)
    {
      auto slot = reinterpret_cast<MemSlot*>((reinterpret_cast<char*>(s)) - offsetof(MemSlot, obj)); // NOLINT
      assert(slot->arena);

      ArenaMem& arena = *slot->arena;
      slot->next = arena.m_head;

      while (
          !arena.m_head.compare_exchange_weak(slot->next, slot, std::memory_order_release, std::memory_order_relaxed))
        ;
    }

    bool isInitialized() const { return m_slotSize != 0; }

  protected:
    struct MemSlot
    {
      MemSlot* next = nullptr;
      ArenaMem* arena = nullptr;
      alignas(OBJ_ALIGN) char obj[];
    };

    static std::size_t calcSlotSize(std::size_t objSize)
    {
      std::size_t s = sizeof(MemSlot) + objSize;

      /*auto rem = s % alignof(std::max_align_t);
      if (rem)
        s = s - rem + alignof(std::max_align_t);*/

      return s;
    }

    std::size_t m_slotSize = 0;
    std::size_t m_slotsInBlock = 0;
    std::list<std::unique_ptr<std::byte[]>> m_memBlocks;
    SpinMutex m_blockAllocMutex;
    std::atomic<MemSlot*> m_head = nullptr;

    MemSlot* addBlock()
    {
      std::scoped_lock lock(m_blockAllocMutex);
      if (m_head)
        return m_head;

      m_memBlocks.emplace_front(new std::byte[m_slotSize * m_slotsInBlock]); // NOLINT

      auto ptr = m_memBlocks.front().get();

      for (std::size_t i = 1; i < m_slotsInBlock; i++)
      {
        reinterpret_cast<MemSlot*>(ptr)->next = reinterpret_cast<MemSlot*>(ptr + m_slotSize); // NOLINT
        reinterpret_cast<MemSlot*>(ptr)->arena = this;                                        // NOLINT
        ptr += m_slotSize;                                                                    // NOLINT
      }

      reinterpret_cast<MemSlot*>(ptr)->next = nullptr; // NOLINT
      reinterpret_cast<MemSlot*>(ptr)->arena = this;   // NOLINT

      return m_head = reinterpret_cast<MemSlot*>(m_memBlocks.front().get()); // NOLINT
    }

    MemSlot* allocMemSlot()
    {
      assert(m_slotSize);

      MemSlot* slot = m_head;
      do
      {
        if (!slot)
          slot = addBlock();
      } while (!m_head.compare_exchange_weak(slot, slot->next));

      return slot;
    }
  };

#else //MUSE2_LOCKLESS_ALLOC

  template <std::size_t OBJ_ALIGN = alignof(std::max_align_t)>
  class ArenaMem
  {
  public:
    static constexpr std::size_t DEFAULT_SLOTS_IN_BLOCK = 1024000; // TODO: reserve

    ArenaMem() = default;

    explicit ArenaMem(std::size_t objSize, std::size_t slotsInBlock = DEFAULT_SLOTS_IN_BLOCK)
      : m_slotSize(calcSlotSize(objSize)), m_slotsInBlock(slotsInBlock)
    {
      assert(m_slotSize);     // NOLINT
      assert(m_slotsInBlock); // NOLINT
    }

    ArenaMem(const ArenaMem&) = delete;

    ArenaMem(ArenaMem&& o) noexcept
      : m_slotSize(o.m_slotSize),
        m_slotsInBlock(o.m_slotsInBlock),
        m_memBlocks(std::move(o.m_memBlocks)),
        m_head(o.m_head.load())
    {
      o.m_slotSize = 0;
      o.m_slotsInBlock = 0;
      o.m_head = nullptr;
    }

    ~ArenaMem() = default;

    ArenaMem& operator=(const ArenaMem&) = delete;

    ArenaMem& operator=(ArenaMem&& o) noexcept
    {
      assert(m_slotSize == 0);

      m_slotSize = o.m_slotSize;
      o.m_slotSize = 0;

      m_slotsInBlock = o.m_slotsInBlock;
      o.m_slotsInBlock = 0;

      m_memBlocks = std::move(o.m_memBlocks);

      m_head = o.m_head.load();
      o.m_head = nullptr;

      return *this;
    }

    void reserve()
    {
      assert(isInitialized());

      if (m_head == nullptr)
        addBlock();
    }

    void* allocate()
    {
      assert(isInitialized());
      return allocMemSlot()->obj;
    }

    static void deallocate(void* s)
    {
      auto slot = reinterpret_cast<MemSlot*>((reinterpret_cast<char*>(s)) - offsetof(MemSlot, obj)); // NOLINT
      assert(slot->arena);

      ArenaMem& arena = *slot->arena;

      std::scoped_lock lock(arena.m_mutex);
      slot->next = arena.m_head;
      arena.m_head = slot;
    }

    bool isInitialized() const { return m_slotSize != 0; }

  protected:
    struct MemSlot
    {
      MemSlot* next = nullptr;
      ArenaMem* arena = nullptr;
      alignas(OBJ_ALIGN) char obj[];
    };

    static std::size_t calcSlotSize(std::size_t objSize)
    {
      std::size_t s = sizeof(MemSlot) + objSize;

      /*auto rem = s % alignof(std::max_align_t);
      if (rem)
        s = s - rem + alignof(std::max_align_t);*/

      return s;
    }

    std::size_t m_slotSize = 0;
    std::size_t m_slotsInBlock = 0;
    std::list<std::unique_ptr<std::byte[]>> m_memBlocks;
    SpinMutex m_mutex;
    std::atomic<MemSlot*> m_head = nullptr;

    void addBlock()
    {
      m_memBlocks.emplace_front(new std::byte[m_slotSize * m_slotsInBlock]); // NOLINT

      auto ptr = m_memBlocks.front().get();

      for (std::size_t i = 1; i < m_slotsInBlock; i++)
      {
        reinterpret_cast<MemSlot*>(ptr)->next = reinterpret_cast<MemSlot*>(ptr + m_slotSize); // NOLINT
        reinterpret_cast<MemSlot*>(ptr)->arena = this;                                        // NOLINT
        ptr += m_slotSize;                                                                    // NOLINT
      }

      reinterpret_cast<MemSlot*>(ptr)->next = nullptr; // NOLINT
      reinterpret_cast<MemSlot*>(ptr)->arena = this;   // NOLINT

      m_head = reinterpret_cast<MemSlot*>(m_memBlocks.front().get()); // NOLINT
    }

    MemSlot* allocMemSlot()
    {
      assert(m_slotSize);

      std::scoped_lock lock(m_mutex);

      if (!m_head)
        addBlock();

      MemSlot* slot = m_head;
      m_head = slot->next;

      return slot;
    }
  };

#endif //MUSE2_LOCKLESS_ALLOC

  //------------------------------------------------------------------------------------------------------------------//

  template <typename T>
  class ArenaAllocatorManager;

  template <typename T>
  class ArenaAllocator
  {
  public:
    using pointer = typename ArenaAllocatorManager<T>::pointer;
    using const_pointer = typename ArenaAllocatorManager<T>::const_pointer;
    using void_pointer = typename ArenaAllocatorManager<T>::void_pointer;
    using const_void_pointer = typename ArenaAllocatorManager<T>::const_void_pointer;
    using value_type = typename ArenaAllocatorManager<T>::value_type;
    using size_type = typename ArenaAllocatorManager<T>::size_type;
    using difference_size = typename ArenaAllocatorManager<T>::difference_size;

    explicit ArenaAllocator(ArenaAllocatorManager<T>& allocMgr) : m_allocMgrPtr(&allocMgr) {}
    ArenaAllocator(const ArenaAllocator&) = default;
    ArenaAllocator(ArenaAllocator&&) noexcept = default;
    ~ArenaAllocator() = default;

    ArenaAllocator& operator=(const ArenaAllocator& o) { m_allocMgrPtr = o.m_allocMgrPtr; }

    ArenaAllocator& operator=(ArenaAllocator&& o) noexcept { m_allocMgrPtr = o.m_allocMgrPtr; }

    bool operator==(const ArenaAllocator& o) { return m_allocMgrPtr == o.m_allocMgrPtr; }

    pointer allocate() { return m_allocMgrPtr->allocate(); }
    pointer allocate(size_type n) { return m_allocMgrPtr->allocate(n); }

    void deallocate(pointer p) { m_allocMgrPtr->deallocate(p); }
    void deallocate(pointer p, size_type n) { m_allocMgrPtr->deallocate(p, n); }

  private:
    ArenaAllocatorManager<T>* m_allocMgrPtr;
  };

  //------------------------------------------------------------------------------------------------------------------//

  template <typename T>
  class ArenaAllocatorManager
  {
  public:
    using pointer = T*;
    using const_pointer = const T*;
    using void_pointer = void*;
    using const_void_pointer = const void*;
    using value_type = T;
    using size_type = std::size_t;
    using difference_size = std::ptrdiff_t;

    explicit ArenaAllocatorManager(std::size_t slotsInBlock = ArenaMem<alignof(T)>::DEFAULT_SLOTS_IN_BLOCK)
      : m_arena(sizeof(T), slotsInBlock)
    {
      m_arena.reserve();
    }

    ArenaAllocatorManager(const ArenaAllocatorManager&) = delete;
    ArenaAllocatorManager(ArenaAllocatorManager&&) = delete;
    ~ArenaAllocatorManager() = default;

    void operator=(const ArenaAllocatorManager&) = delete;
    void operator=(ArenaAllocatorManager&&) = delete;

    ArenaAllocator<T> getAllocator() { return ArenaAllocator<T>(*this); }

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    pointer allocate() { return reinterpret_cast<pointer>(m_arena.allocate()); }
    pointer allocate(size_type n)
    {
      if (_unlikely(n != 1))
        throw std::bad_alloc();
      return allocate();
    }
    void deallocate(pointer p) { m_arena.deallocate(p); }
    void deallocate(pointer p, size_type) { m_arena.deallocate(p); }

  private:
    ArenaMem<alignof(T)> m_arena;
  };

  //------------------------------------------------------------------------------------------------------------------//

  constexpr std::size_t ARENA_SHARED_PTR_MAX_ALIGN = 8;

  //------------------------------------------------------------------------------------------------------------------//

  namespace impl
  {
    struct CntObject
    {
      static std::size_t calcSize(std::size_t objSize) { return sizeof(CntObject) + objSize; }
      explicit CntObject(bool arena) : arena(arena) {}
      uint32_t refCnt = 0;
      bool arena;
      alignas(ARENA_SHARED_PTR_MAX_ALIGN) char obj[];
    };
  } // namespace impl

  template <typename T>
  class SharedPtr;

  template <typename T>
  SharedPtr<T> allocateNonArena(std::size_t objSize);

  template <typename T>
  class SharedPtr
  {
    static_assert(alignof(T) <= ARENA_SHARED_PTR_MAX_ALIGN);

  public:
    SharedPtr() = default;

    SharedPtr(const SharedPtr& s) : m_co(s.m_co) { countUp(); }

    SharedPtr(SharedPtr&& s) noexcept : m_co(s.m_co) { s.m_co = nullptr; }

    ~SharedPtr() { countDown(); }

    SharedPtr& operator=(const SharedPtr& s)
    {
      if (this != &s)
      {
        countDown();
        m_co = s.m_co;
        countUp();
      }

      return *this;
    }

    SharedPtr<T>& operator=(SharedPtr&& s) noexcept
    {
      if (&s != this)
      {
        countDown();
        m_co = s.m_co;
        s.m_co = nullptr;
      }

      return *this;
    }

    T* get()
    {
      return reinterpret_cast<T*>(m_co->obj); // NOLINT
    }

    const T* get() const
    {
      return reinterpret_cast<T*>(m_co->obj); // NOLINT
    }

    operator bool() const { return m_co != nullptr; } // NOLINT(google-explicit-constructor)

    T* operator->()
    {
      return reinterpret_cast<T*>(m_co->obj); // NOLINT
    }

    const T* operator->() const
    {
      return reinterpret_cast<T*>(m_co->obj); // NOLINT
    }

    template <typename TT = T>
    std::enable_if_t<!std::is_void_v<TT>, TT&> operator*()
    {
      return *reinterpret_cast<TT*>(m_co->obj); // NOLINT
    }

    template <typename TT = T>
    std::enable_if_t<!std::is_void_v<TT>, const TT&> operator*() const
    {
      return *reinterpret_cast<TT*>(m_co->obj); // NOLINT
    }

    void reset()
    {
      countDown();
      m_co = nullptr;
    }

  private:
    impl::CntObject* m_co = nullptr;

    explicit SharedPtr(impl::CntObject* co) : m_co(co) { countUp(); }

    template <typename Y>
    explicit SharedPtr(const SharedPtr<Y>& s) : m_co(s.m_co)
    {
      countUp();
    }

    template <typename Y>
    explicit SharedPtr(SharedPtr<Y>&& s) : m_co(s.m_co)
    {
      s.m_co = nullptr;
    }

    void countUp()
    {
      if (m_co)
        __atomic_add_fetch(&m_co->refCnt, 1, __ATOMIC_RELAXED);
    }

    void countDown()
    {
      if (m_co && __atomic_sub_fetch(&m_co->refCnt, 1, __ATOMIC_ACQ_REL) == 0)
      {
        if (_likely(m_co->arena)) // NOLINT(clang-analyzer-cplusplus.NewDelete)
          ArenaMem<alignof(T)>::deallocate(m_co);
        else
          ::operator delete(m_co);
      }
    }

    friend class ArenaMemRefCount;
    template <typename Y>
    friend class SharedPtr;
    template <typename To, typename From>
    friend SharedPtr<To> reinterpretPtrCast(const SharedPtr<From>&); // NOLINT
    template <typename To, typename From>
    friend SharedPtr<To> reinterpretPtrCast(SharedPtr<From>&&); // NOLINT
    friend SharedPtr<T> allocateNonArena<T>(std::size_t objSize);
  };

  //------------------------------------------------------------------------------------------------------------------//

  template <typename T, typename... TArgs>
  SharedPtr<T> makeSharedNonArena(TArgs&&... args)
  {
    auto c = reinterpret_cast<impl::CntObject*>(::operator new(impl::CntObject::calcSize(sizeof(T)))); // NOLINT
    new (c) impl::CntObject(false);
    new (c->obj) T(std::forward<TArgs>(args)...);
    return SharedPtr<T>(c);
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename T>
  SharedPtr<T> allocateNonArena(std::size_t objSize)
  {
    auto c = reinterpret_cast<impl::CntObject*>(::operator new(impl::CntObject::calcSize(objSize))); // NOLINT
    new (c) impl::CntObject(false);
    return SharedPtr<T>(c);
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename To, typename From>
  SharedPtr<To> reinterpretPtrCast(const SharedPtr<From>& p)
  {
    return SharedPtr<To>(p);
  }

  template <typename To, typename From>
  SharedPtr<To> reinterpretPtrCast(SharedPtr<From>&& p)
  {
    return SharedPtr<To>(std::move(p));
  }

  //------------------------------------------------------------------------------------------------------------------//

  class ArenaMemRefCount : ArenaMem<ARENA_SHARED_PTR_MAX_ALIGN>
  {
  private:
    using ArenaMemBase = ArenaMem<ARENA_SHARED_PTR_MAX_ALIGN>;

  public:
    ArenaMemRefCount() = default;

    explicit ArenaMemRefCount(std::size_t objSize, std::size_t initSlotAlloc = ArenaMemBase::DEFAULT_SLOTS_IN_BLOCK)
      : ArenaMem(impl::CntObject::calcSize(objSize), initSlotAlloc), m_objSize(objSize)
    {}
    ~ArenaMemRefCount() = default;

    ArenaMemRefCount(const ArenaMemRefCount&) = delete;

    ArenaMemRefCount(ArenaMemRefCount&& o) noexcept : ArenaMemBase(std::move(o)), m_objSize(o.m_objSize)
    {
      o.m_objSize = 0;
    }

    ArenaMemRefCount& operator=(const ArenaMemRefCount&) = delete;

    ArenaMemRefCount& operator=(ArenaMemRefCount&& o) noexcept
    {
      m_objSize = o.m_objSize;
      o.m_objSize = 0;
      static_cast<ArenaMemBase&>(*this) = std::move(o);

      return *this;
    }

    bool isInitialized() const { return m_objSize != 0; }

    void reserve() { ArenaMemBase::reserve(); }

    template <typename T, typename... TArgs>
    SharedPtr<T> makeShared(TArgs&&... args)
    {
      assert(m_objSize);
      assert(sizeof(T) <= m_objSize);
      auto c = reinterpret_cast<impl::CntObject*>(ArenaMemBase::allocate()); // NOLINT
      new (c) impl::CntObject(true);
      new (c->obj) T(std::forward<TArgs>(args)...);
      return SharedPtr<T>(c);
    }

    template <typename T>
    SharedPtr<T> allocate()
    {
      assert(m_objSize);
      assert(sizeof(T) <= m_objSize);
      auto c = reinterpret_cast<impl::CntObject*>(ArenaMemBase::allocate()); // NOLINT
      new (c) impl::CntObject(true);
      return SharedPtr<T>(c);
    }

  private:
    std::size_t m_objSize = 0;
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::util::arena
