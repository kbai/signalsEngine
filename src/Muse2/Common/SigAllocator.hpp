#pragma once

#include "Exception.hpp"
#include "Signal.hpp"

#include <Muse2/Util/ArenaMem.hpp>
#include <Muse2/Util/Misc.hpp>
#include <Muse2/Util/SpinMutex.hpp>

#include <cmath>
#include <cstdint>
#include <memory>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  template <typename T>
  using SharedSig = muse2::util::arena::SharedPtr<T>;
  using SigPtr = SharedSig<SigHeader>;

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TSig>
  SigPtr signalPtrUpcast(const SharedSig<TSig>& sigPtr)
  {
    static_assert(IsSignal_v<TSig>);
    return util::arena::reinterpretPtrCast<SigHeader>(sigPtr);
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TSig>
  SigPtr signalPtrUpcast(SharedSig<TSig>&& sigPtr)
  {
    static_assert(IsSignal_v<TSig>);
    return util::arena::reinterpretPtrCast<SigHeader>(std::move(sigPtr));
  }

  //------------------------------------------------------------------------------------------------------------------//

  class SigAllocator
  {
  public:
    SigAllocator();

    SigAllocator(const SigAllocator&) = delete;
    SigAllocator(SigAllocator&&) = delete;
    ~SigAllocator() = default;

    SigAllocator& operator=(const SigAllocator&) = delete;
    SigAllocator& operator=(SigAllocator&&) = delete;

    void reserve(uint32_t sigSize);

    template <typename TSig>
    SharedSig<TSig> allocate(uint32_t sigSize)
    {
      uint32_t index = calcArenaIndex(sigSize);

      if (_likely(index <= ARENA_SLOT_MAX - ARENA_SLOT_BASE))
        return m_arenas[index].allocate<TSig>();
      else
        return util::arena::allocateNonArena<TSig>(sigSize);
    }

    template <typename TSig, typename... TArgs>
    SharedSig<TSig> makeShared(TArgs&&... args)
    {
      static_assert(TSig::DIMS == 0);
      auto sigSize = TSig::getSigSize();
      auto sigPtr = allocate<TSig>(sigSize);
      new (sigPtr.get()) TSig(std::forward<TArgs>(args)...);
      return sigPtr;
    }

    template <typename TSig, typename... TArgs>
    SharedSig<TSig> makeSharedVector(SigDim vectorSize, TArgs&&... args)
    {
      static_assert(TSig::DIMS == 1);
      auto sigSize = TSig::getSigSize(vectorSize);
      auto sigPtr = allocate<TSig>(sigSize);
      new (sigPtr.get()) TSig(vectorSize, std::forward<TArgs>(args)...);
      return sigPtr;
    }

  private:
    static constexpr uint32_t ARENA_SLOT_BASE = 4;
    static constexpr uint32_t ARENA_SLOT_MAX = 9;

    inline static uint32_t calcArenaIndex(uint32_t sigSize)
    {
      uint32_t i = util::fastLog2RoundUp(sigSize);
      return (i < ARENA_SLOT_BASE) ? 0 : (i - ARENA_SLOT_BASE);
    }

    util::SpinMutex m_arenasMutex;
    std::array<util::arena::ArenaMemRefCount, ARENA_SLOT_MAX - ARENA_SLOT_BASE + 1> m_arenas;
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
