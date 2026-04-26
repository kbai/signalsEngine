#pragma once

#include "KeyIndexMap.hpp"
#include "ShmemTypes.hpp"
#include <boost/interprocess/mapped_region.hpp>
#include <boost/interprocess/shared_memory_object.hpp>
#include <sstream>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  template <typename TIndex, typename TKey>
  class ShmemKeyIndexMap : public KeyIndexMap<TIndex, TKey>
  {
  public:
    using Magic = uint64_t;

    ShmemKeyIndexMap() = default;

    ShmemKeyIndexMap(Local, TIndex capacity) noexcept : KeyIndexMap<TIndex, TKey>(nullptr, capacity) {}

    ShmemKeyIndexMap(SharedNew, const std::string_view& shmemName, Magic magic, TIndex capacity, bool failIfExists)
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

        shm.truncate(calcRequiredMemSize(capacity));

        m_shmRegion = boost::interprocess::mapped_region(shm, boost::interprocess::read_write);

        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        auto headerPtr = reinterpret_cast<Header*>(m_shmRegion.get_address());

        static_cast<KeyIndexMap<TIndex, TKey>&>(*this) = KeyIndexMap<TIndex, TKey>(headerPtr->buf, capacity);

        __atomic_store_n(&headerPtr->magic, magic, __ATOMIC_RELEASE);
      }
      catch (const std::exception& ex)
      {
        cleanup();
        RETHROW_CONFIG_EX(ex, "Could not create KeyIndexMap shmem '" << shmemName << "'.");
      }
    }

    ShmemKeyIndexMap(SharedResume, const std::string_view& shmemName, Magic magic, TIndex capacity)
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
          throw std::runtime_error("Incompatible or uninitialized shared memory.");

        static_cast<KeyIndexMap<TIndex, TKey>&>(*this) = KeyIndexMap<TIndex, TKey>(headerPtr->buf);

        if (KeyIndexMap<TIndex, TKey>::getCapacity() < capacity)
          throw std::runtime_error("Insufficient capacity.");

        m_removeShmemOnDestruction = true;
      }
      catch (const std::exception& ex)
      {
        cleanup();
        RETHROW_CONFIG_EX(ex, "Could not resume KeyIndexMap shmem '" << shmemName << "'.");
      }
    }

    ShmemKeyIndexMap(SharedAttach, const std::string_view& shmemName, Magic magic) : m_shmemName(shmemName)
    {
      try
      {
        boost::interprocess::shared_memory_object shm(
            boost::interprocess::open_only, m_shmemName.data(), boost::interprocess::read_only);

        m_shmRegion = boost::interprocess::mapped_region(shm, boost::interprocess::read_only);

        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
        auto headerPtr = reinterpret_cast<Header*>(m_shmRegion.get_address());

        if (__atomic_load_n(&headerPtr->magic, __ATOMIC_ACQUIRE) != magic)
          throw std::runtime_error("Incompatible or uninitialized shared memory.");

        static_cast<KeyIndexMap<TIndex, TKey>&>(*this) = KeyIndexMap<TIndex, TKey>(headerPtr->buf);
      }
      catch (const std::exception& ex)
      {
        cleanup();
        RETHROW_CONFIG_EX(ex, "Could not attach to KeyIndexMap shmem '" << shmemName << "'.");
      }
    }

    ~ShmemKeyIndexMap() noexcept { cleanup(); }

    ShmemKeyIndexMap(const ShmemKeyIndexMap& o) = delete;

    ShmemKeyIndexMap(ShmemKeyIndexMap&& o) noexcept
      : KeyIndexMap<TIndex, TKey>(std::move(o)),
        m_shmRegion(std::move(o.m_shmRegion)),
        m_shmemName(std::move(o.m_shmemName)),
        m_removeShmemOnDestruction(o.m_removeShmemOnDestruction)
    {
      o.m_removeShmemOnDestruction = false;
    }

    ShmemKeyIndexMap& operator=(const ShmemKeyIndexMap& o) = delete;

    ShmemKeyIndexMap& operator=(ShmemKeyIndexMap&& o) noexcept
    {
      cleanup();

      m_shmRegion = std::move(o.m_shmRegion);
      m_shmemName = std::move(o.m_shmemName);
      m_removeShmemOnDestruction = o.m_removeShmemOnDestruction;
      o.m_removeShmemOnDestruction = false;
      KeyIndexMap<TIndex, TKey>::operator=(std::move(o));

      return *this;
    }

  private:
    struct Header
    {
      Magic magic;
      alignas(ShmemKeyIndexMap::REQUIRED_STORAGE_ALIGNENT) char buf[];
    };

    boost::interprocess::mapped_region m_shmRegion;
    std::string m_shmemName;
    bool m_removeShmemOnDestruction = false;

    static std::size_t calcRequiredMemSize(TIndex capacity) noexcept
    {
      return sizeof(Header) + KeyIndexMap<TIndex, TKey>::calcRequiredMemSize(capacity);
    }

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
} // end namespace muse2::util
