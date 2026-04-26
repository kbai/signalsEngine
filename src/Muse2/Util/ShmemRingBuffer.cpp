#include "ShmemRingBuffer.hpp"
#include <sstream>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  ShmemRingBuffer::ShmemRingBuffer(Local, uint32_t objSize, uint32_t capacity)
    : BinRingBuffer(Local(), objSize, capacity)
  {}

  //------------------------------------------------------------------------------------------------------------------//

  ShmemRingBuffer::ShmemRingBuffer(SharedNew, const std::string_view& shmemName, Magic magic, uint32_t objSize,
      uint32_t capacity, uint32_t clientHeaderSize, const std::function<void(void*)>& headerInitFunc, bool failIfExists)
    : m_clientHeaderSize(clientHeaderSize), m_shmemName(shmemName)
  {
    try
    {
      boost::interprocess::shared_memory_object shm;

      if (failIfExists)
        shm = boost::interprocess::shared_memory_object(
            boost::interprocess::create_only, m_shmemName.data(), boost::interprocess::read_write);
      else
        shm = boost::interprocess::shared_memory_object(
            boost::interprocess::open_or_create, m_shmemName.data(), boost::interprocess::read_write);

      auto shmemSize = calcRequiredMemSize(clientHeaderSize, objSize, capacity);

      shm.truncate(shmemSize);

      m_shmRegion = boost::interprocess::mapped_region(shm, boost::interprocess::read_write);

      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      m_headerPtr = reinterpret_cast<Header*>(m_shmRegion.get_address());

      std::memset(m_headerPtr, 0, shmemSize);

      headerInitFunc(static_cast<void*>(m_headerPtr->clientHeader));

      static_cast<BinRingBuffer&>(*this) = BinRingBuffer(SharedNew(),
          reinterpret_cast<char*>(m_headerPtr) + calcRingBufferOffset(clientHeaderSize), // NOLINT
          objSize, capacity);

      __atomic_store_n(&m_headerPtr->magic, magic, __ATOMIC_RELEASE);
    }
    catch (const boost::interprocess::interprocess_exception& ex)
    {
      cleanup();
      std::stringstream ss;
      ss << "Could not create shmem '" << shmemName << "' [" << ex.what() << "].";
      throw std::runtime_error(ss.str());
    }
    catch (...)
    {
      cleanup();
      throw;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//


  ShmemRingBuffer::ShmemRingBuffer(SharedResume, const std::string_view& shmemName, Magic magic, uint32_t objSize,
      uint32_t capacity, const std::function<uint32_t(void*)>& headerInspectFunc)
    : m_shmemName(shmemName)
  {
    try
    {
      boost::interprocess::shared_memory_object shm(
          boost::interprocess::open_only, m_shmemName.data(), boost::interprocess::read_write);

      m_shmRegion = boost::interprocess::mapped_region(shm, boost::interprocess::read_write);

      m_headerPtr = reinterpret_cast<Header*>(m_shmRegion.get_address()); // NOLINT

      if (__atomic_load_n(&m_headerPtr->magic, __ATOMIC_ACQUIRE) != magic)
      {
        std::stringstream ss;
        ss << "Incompatible or uninitialized shmem '" << m_shmemName << "'.";
        throw std::runtime_error(ss.str());
      }

      m_clientHeaderSize = headerInspectFunc(static_cast<void*>(m_headerPtr->clientHeader));

      static_cast<BinRingBuffer&>(*this) = BinRingBuffer(SharedResume(),
          reinterpret_cast<char*>(m_headerPtr) + calcRingBufferOffset(m_clientHeaderSize), objSize, capacity); // NOLINT

      m_removeShmemOnDestruction = true;
    }
    catch (const boost::interprocess::interprocess_exception& ex)
    {
      cleanup();
      std::stringstream ss;
      ss << "Could not open shmem '" << m_shmemName << "' [" << ex.what() << "].";
      throw std::runtime_error(ss.str());
    }
    catch (...)
    {
      cleanup();
      throw;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  ShmemRingBuffer::ShmemRingBuffer(SharedAttach, const std::string_view& shmemName, Magic magic,
      const std::function<uint32_t(void*)>& headerInspectFunc)
    : m_shmemName(shmemName)
  {
    try
    {
      boost::interprocess::shared_memory_object shm(
          boost::interprocess::open_only, m_shmemName.data(), boost::interprocess::read_only);

      m_shmRegion = boost::interprocess::mapped_region(shm, boost::interprocess::read_only);

      m_headerPtr = reinterpret_cast<Header*>(m_shmRegion.get_address()); // NOLINT

      if (__atomic_load_n(&m_headerPtr->magic, __ATOMIC_ACQUIRE) != magic)
      {
        std::stringstream ss;
        ss << "Incompatible or uninitialized shmem '" << m_shmemName << "'.";
        throw std::runtime_error(ss.str());
      }

      m_clientHeaderSize = headerInspectFunc(static_cast<void*>(m_headerPtr->clientHeader));

      static_cast<BinRingBuffer&>(*this) = BinRingBuffer(
          SharedAttach(), reinterpret_cast<char*>(m_headerPtr) + calcRingBufferOffset(m_clientHeaderSize)); // NOLINT
    }
    catch (const boost::interprocess::interprocess_exception& ex)
    {
      cleanup();
      std::stringstream ss;
      ss << "Could not open shmem '" << m_shmemName << "' [" << ex.what() << "].";
      throw std::runtime_error(ss.str());
    }
    catch (...)
    {
      cleanup();
      throw;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  ShmemRingBuffer::ShmemRingBuffer(ShmemRingBuffer&& o) noexcept
    : BinRingBuffer(std::move(o)),
      m_headerPtr(o.m_headerPtr),
      m_shmRegion(std::move(o.m_shmRegion)),
      m_shmemName(std::move(o.m_shmemName)),
      m_removeShmemOnDestruction(o.m_removeShmemOnDestruction)
  {
    o.m_headerPtr = nullptr;
    o.m_removeShmemOnDestruction = false;
  }

  //------------------------------------------------------------------------------------------------------------------//

  ShmemRingBuffer::~ShmemRingBuffer() noexcept { cleanup(); }

  //------------------------------------------------------------------------------------------------------------------//

  ShmemRingBuffer& ShmemRingBuffer::operator=(ShmemRingBuffer&& o) noexcept
  {
    cleanup();

    m_headerPtr = o.m_headerPtr;
    m_shmRegion = std::move(o.m_shmRegion);
    m_shmemName = std::move(o.m_shmemName);
    m_removeShmemOnDestruction = o.m_removeShmemOnDestruction;

    o.m_headerPtr = nullptr;
    o.m_removeShmemOnDestruction = false;

    BinRingBuffer::operator=(std::move(o));

    return *this;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ShmemRingBuffer::cleanup() noexcept
  {
    if (m_removeShmemOnDestruction)
    {
      //boost::interprocess::shared_memory_object::remove(m_shmemName.c_str());
      m_removeShmemOnDestruction = false;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::util
