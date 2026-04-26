#pragma once

#include "BinRingBuffer.hpp"
#include "Misc.hpp"

#include <boost/interprocess/mapped_region.hpp>
#include <boost/interprocess/shared_memory_object.hpp>

#include <functional>
#include <sstream>
#include <string_view>
#include <tuple>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  class ShmemRingBuffer : public BinRingBuffer
  {
  public:
    using Magic = uint64_t;

    ShmemRingBuffer() = default;
    ShmemRingBuffer(Local, uint32_t objSize, uint32_t capacity);

    ShmemRingBuffer(SharedNew, const std::string_view& shmemName, Magic magic, uint32_t objSize, uint32_t capacity,
        uint32_t clientHeaderSize, const std::function<void(void*)>& headerInitFunc, bool failIfExists);

    ShmemRingBuffer(SharedResume, const std::string_view& shmemName, Magic magic, uint32_t objSize, uint32_t capacity,
        const std::function<uint32_t(void*)>& headerInspectFunc);

    ShmemRingBuffer(SharedAttach, const std::string_view& shmemName, Magic magic,
        const std::function<uint32_t(void*)>& headerInspectFunc);

    ShmemRingBuffer(const ShmemRingBuffer&) = delete;
    ShmemRingBuffer(ShmemRingBuffer&&) noexcept;
    ~ShmemRingBuffer() noexcept;

    ShmemRingBuffer& operator=(const ShmemRingBuffer&) = delete;
    ShmemRingBuffer& operator=(ShmemRingBuffer&&) noexcept;

    const void* getClientHeader() const { return m_headerPtr->clientHeader; }

  private:
    struct Header
    {
      Magic magic;
      alignas(uint64_t) char clientHeader[];
      //alignas(BinRingBuffer::REQUIRED_STORAGE_ALIGNMENT) char buf[];
    };

    Header* m_headerPtr = nullptr;
    uint32_t m_clientHeaderSize = 0;
    boost::interprocess::mapped_region m_shmRegion;
    std::string m_shmemName;
    bool m_removeShmemOnDestruction = false;

    static uint32_t calcRingBufferOffset(uint32_t clientHeaderSize)
    {
      return util::align(sizeof(Header) + clientHeaderSize, BinRingBuffer::REQUIRED_STORAGE_ALIGNMENT);
    }

    static uint32_t calcRequiredMemSize(uint32_t clientHeaderSize, uint32_t objSize, uint32_t capacity)
    {
      return calcRingBufferOffset(clientHeaderSize) + BinRingBuffer::calcRingBufSize(objSize, capacity);
    }

    void cleanup() noexcept;
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::util
