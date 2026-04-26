#include "SigAllocator.hpp"

namespace muse2
{
    SigAllocator::SigAllocator()
    {
        for(std::size_t index  = 0; index < m_arenas.size(); ++ index){
            std::size_t maxObjSize = std::exp2(index + ARENA_SLOT_BASE);
            std::size_t slotsInBlocks = 1'600'000L / maxObjSize;

            m_arenas[index] = util::arena::ArenaMemRefCount(maxObjSize, slotsInBlocks);
        }
    }

    void SigAllocator::reserve(uint32_t sigSize){
        uint32_t index = calcArenaIndex(sigSize);
        if(index <= ARENA_SLOT_MAX - ARENA_SLOT_BASE)
        m_arenas[index].reserve();
    }
}