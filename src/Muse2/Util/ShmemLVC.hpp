#pragma once

#include "BinLVC.hpp"
#include "Exception.hpp"
#include <boost/interprocess/mapped_region.hpp>
#include <boost/interprocess/shared_memory_object.hpp>
#include <sstream>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  template <std::size_t OBJ_ALIGNMENT = 1, typename TClientHeader = char>
  class ShmemLVC : public BinLVC<OBJ_ALIGNMENT>
  {
  public:
    using Magic = uint64_t;

    using typename BinLVC<OBJ_ALIGNMENT>::Index;

    ShmemLVC() = default;

    ShmemLVC(Local, Index capacity, uint32_t maxObjSize) noexcept : BinLVC<OBJ_ALIGNMENT>(Local(), capacity, maxObjSize)
    {}

    ShmemLVC(SharedNew, const std::string_view& shmemName, Magic magic, Index capacity, uint32_t maxObjSize,
        bool failIfExists, const TClientHeader& clientHeader = 0)
      : m_shmemName(shmemName), m_removeShmemOnDestruction(true)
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

        shm.truncate(calcRequiredMemSize(capacity, maxObjSize));

        m_shmRegion = boost::interprocess::mapped_region(shm, boost::interprocess::read_write);

        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        auto headerPtr = reinterpret_cast<Header*>(m_shmRegion.get_address());

        new (&headerPtr->clientHeader) TClientHeader(clientHeader);

        static_cast<BinLVC<OBJ_ALIGNMENT>&>(*this)
            = BinLVC<OBJ_ALIGNMENT>(SharedNew(), headerPtr->buf, capacity, maxObjSize);

        __atomic_store_n(&headerPtr->magic, magic, __ATOMIC_RELEASE);
      }
      catch (const std::exception& ex)
      {
        cleanup();
        RETHROW_EX(ex, std::runtime_error, "Could not create new LVC shmem '" << shmemName << "'.");
      }
    }

    /**
     *
     * @param shmemName
     * @param magic
     * @param capacity
     * @param maxObjSize Maximum expected object size. Will not be checked if 0 is passed.
     * @param checkExactObjSize
     */
    ShmemLVC(SharedResume, const std::string_view& shmemName, Magic magic, Index capacity, uint32_t maxObjSize,
        bool checkExactObjSize = false)
      : m_shmemName(shmemName)
    {
      try
      {
        boost::interprocess::shared_memory_object shm(
            boost::interprocess::open_only, m_shmemName.data(), boost::interprocess::read_write);

        m_shmRegion = boost::interprocess::mapped_region(shm, boost::interprocess::read_write);

        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        auto headerPtr = reinterpret_cast<Header*>(m_shmRegion.get_address());

        if (__atomic_load_n(&headerPtr->magic, __ATOMIC_ACQUIRE) != magic)
        {
          std::stringstream ss;
          ss << "Incompatible or uninitialized shmem '" << shmemName << "'.";
          throw std::runtime_error(ss.str());
        }

        static_cast<BinLVC<OBJ_ALIGNMENT>&>(*this)
            = BinLVC<OBJ_ALIGNMENT>(SharedResume(), headerPtr->buf, capacity, maxObjSize, checkExactObjSize);

        m_removeShmemOnDestruction = true;
      }
      catch (const std::exception& ex)
      {
        cleanup();
        RETHROW_EX(ex, std::runtime_error, "Could not resume LVC shmem '" << shmemName << "'.");
      }
      catch (...)
      {
        cleanup();
        throw;
      }
    }

    ShmemLVC(SharedAttach, const std::string_view& shmemName, Magic magic) : m_shmemName(shmemName)
    {
      try
      {
        boost::interprocess::shared_memory_object shm(
            boost::interprocess::open_only, m_shmemName.data(), boost::interprocess::read_only);

        m_shmRegion = boost::interprocess::mapped_region(shm, boost::interprocess::read_only);

        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        auto headerPtr = reinterpret_cast<Header*>(m_shmRegion.get_address());

        if (__atomic_load_n(&headerPtr->magic, __ATOMIC_ACQUIRE) != magic)
        {
          std::stringstream ss;
          ss << "Incompatible or uninitialized shmem '" << shmemName << "'.";
          throw std::runtime_error(ss.str());
        }

        static_cast<BinLVC<OBJ_ALIGNMENT>&>(*this) = BinLVC<OBJ_ALIGNMENT>(SharedAttach(), headerPtr->buf);
      }
      catch (const std::exception& ex)
      {
        cleanup();
        RETHROW_EX(ex, std::runtime_error, "Could not attach to LVC shmem '" << shmemName << "'.");
      }
    }

    ShmemLVC(const ShmemLVC& o) = delete;

    ShmemLVC(ShmemLVC&& o) noexcept
      : BinLVC<OBJ_ALIGNMENT>(std::move(o)),
        m_shmRegion(std::move(o.m_shmRegion)),
        m_shmemName(std::move(o.m_shmemName)),
        m_removeShmemOnDestruction(o.m_removeShmemOnDestruction)
    {
      o.m_removeShmemOnDestruction = false;
    }

    ~ShmemLVC() noexcept { cleanup(); }

    const TClientHeader& getClientHeader() const noexcept
    {
      assert(m_shmRegion.get_address());
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      return reinterpret_cast<Header*>(m_shmRegion.get_address())->clientHeader;
    }

    ShmemLVC& operator=(const ShmemLVC& o) = delete;

    ShmemLVC& operator=(ShmemLVC&& o) noexcept
    {
      cleanup();

      m_shmRegion = std::move(o.m_shmRegion);
      m_shmemName = std::move(o.m_shmemName);
      m_removeShmemOnDestruction = o.m_removeShmemOnDestruction;
      o.m_removeShmemOnDestruction = false;
      BinLVC<OBJ_ALIGNMENT>::operator=(std::move(o));

      return *this;
    }

  private:
    struct Header
    {
      Magic magic;
      TClientHeader clientHeader;
      alignas(BinLVC<OBJ_ALIGNMENT>::REQUIRED_STORAGE_ALIGNENT) char buf[];
    };

    static std::size_t calcRequiredMemSize(Index capacity, uint32_t maxObjSize) noexcept
    {
      return sizeof(Header) + BinLVC<OBJ_ALIGNMENT>::calcRequiredMemSize(capacity, maxObjSize);
    }

    boost::interprocess::mapped_region m_shmRegion;
    std::string m_shmemName;
    bool m_removeShmemOnDestruction = false;

    void cleanup() noexcept
    {
      if (m_removeShmemOnDestruction)
      {
        //boost::interprocess::shared_memory_object::remove(m_shmemName.c_str());
        m_removeShmemOnDestruction = false;
      }
    }
  };

  //------------------------------------------------------------------------------------------------------------------//
} // namespace muse2::util
