#include "ShmemInstanceInfo.hpp"

#include "DateTime.hpp"
#include "Exception.hpp"

#include <Muse2/Util/Misc.hpp>

#include <boost/interprocess/shared_memory_object.hpp>

#include <sstream>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  std::string ShmemInstanceInfo::buildShmemName(const std::string_view& instance)
  {
    std::stringstream ss;
    ss << "muse2-" << instance << "-info";
    return ss.str();
  }

  //------------------------------------------------------------------------------------------------------------------//

  ShmemInstanceInfo::ShmemInstanceInfo(SharedNew, const std::string_view& instance, std::chrono::minutes utcOffset,
      std::chrono::milliseconds hbPeriod, bool failIfExists)
  {
    try
    {
      boost::interprocess::shared_memory_object shm;

      if (failIfExists)
        shm = boost::interprocess::shared_memory_object(
            boost::interprocess::create_only, buildShmemName(instance).c_str(), boost::interprocess::read_write);
      else
        shm = boost::interprocess::shared_memory_object(
            boost::interprocess::open_or_create, buildShmemName(instance).c_str(), boost::interprocess::read_write);

      shm.truncate(sizeof(InstanceInfo));

      m_shmRegion = boost::interprocess::mapped_region(shm, boost::interprocess::read_write);

      m_infoPtr = reinterpret_cast<InstanceInfo*>(m_shmRegion.get_address()); // NOLINT

      auto now = Clock::nonBulletNow();
      new (m_infoPtr) InstanceInfo{0, MUSE2_VERSION, hbPeriod, utcOffset, now, now.time_since_epoch().count()};

      __atomic_store_n(&m_infoPtr->magic, MAGIC, __ATOMIC_RELEASE);

      m_hbPeriod = hbPeriod;
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX(ex, "Could not create ShmemInstanceInfo '" << instance << "'.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  ShmemInstanceInfo::ShmemInstanceInfo(SharedResume, const std::string_view& instance, std::chrono::minutes utcOffset,
      std::chrono::milliseconds hbPeriod)
  {
    try
    {
      boost::interprocess::shared_memory_object shm(
          boost::interprocess::open_only, buildShmemName(instance).c_str(), boost::interprocess::read_write);

      m_shmRegion = boost::interprocess::mapped_region(shm, boost::interprocess::read_write);

      m_infoPtr = reinterpret_cast<InstanceInfo*>(m_shmRegion.get_address()); // NOLINT

      if (__atomic_load_n(&m_infoPtr->magic, __ATOMIC_ACQUIRE) != MAGIC)
        throw std::runtime_error("Incompatible or uninitialized shared memory.");

      //--------------------------------------------------------------------------------------------------------------//
      // Check compatibility
      //--------------------------------------------------------------------------------------------------------------//

      // Version
      if (m_infoPtr->version.major != MUSE2_VERSION.major || m_infoPtr->version.minor != MUSE2_VERSION.minor
          || m_infoPtr->version.patch != MUSE2_VERSION.patch)
      {
        std::stringstream ss;
        ss << "Incompatible Muse2 version: (current: " << MUSE2_VERSION_STR << ", shmem: " << m_infoPtr->version.major
           << '.' << m_infoPtr->version.minor << '.' << m_infoPtr->version.patch << ").";
        throw std::runtime_error(ss.str());
      }

      // Heartbeat Period
      m_hbPeriod = std::chrono::milliseconds(m_infoPtr->heartbeatPeriodMs);

      if (hbPeriod != m_hbPeriod)
      {
        std::stringstream ss;
        ss << "Different Heartbeat Period requested (current: " << hbPeriod.count()
           << "ms, shmem: " << m_hbPeriod.count() << "ms).";
        throw std::runtime_error(ss.str());
      }

      // UTC Offset
      if (m_infoPtr->utcOffsetMin != utcOffset)
      {
        std::stringstream ss;
        ss << "Different UTC Offset requested (current: " << utcOffset.count()
           << "ms, shmem: " << m_infoPtr->utcOffsetMin.count() << "ms).";
        throw std::runtime_error(ss.str());
      }

      // Set start time
      m_infoPtr->startTime = Clock::nonBulletNow();
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX(ex, "Could not resume ShmemInstanceInfo '" << instance << "'.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  ShmemInstanceInfo::ShmemInstanceInfo(SharedAttach, const std::string_view& instance)
  {
    try
    {
      boost::interprocess::shared_memory_object shm(
          boost::interprocess::open_only, buildShmemName(instance).c_str(), boost::interprocess::read_only);

      m_shmRegion = boost::interprocess::mapped_region(shm, boost::interprocess::read_only);

      m_infoPtr = reinterpret_cast<InstanceInfo*>(m_shmRegion.get_address()); // NOLINT

      if (__atomic_load_n(&m_infoPtr->magic, __ATOMIC_ACQUIRE) != MAGIC)
        throw std::runtime_error("Incompatible or uninitialized shared memory.");

      m_hbPeriod = std::chrono::milliseconds(m_infoPtr->heartbeatPeriodMs);
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX(ex, "Could not attach to ShmemInstanceInfo '" << instance << "'.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  ShmemInstanceInfo::ShmemInstanceInfo(ShmemInstanceInfo&& o) noexcept
  {
    assert(!o.m_hbLoopRunning);

    m_infoPtr = o.m_infoPtr;
    m_shmRegion = std::move(o.m_shmRegion);
    m_hbPeriod = o.m_hbPeriod;
  }

  //------------------------------------------------------------------------------------------------------------------//

  ShmemInstanceInfo& ShmemInstanceInfo::operator=(ShmemInstanceInfo&& o) noexcept
  {
    assert(!m_hbLoopRunning && !o.m_hbLoopRunning);

    m_infoPtr = o.m_infoPtr;
    m_shmRegion = std::move(o.m_shmRegion);
    m_hbPeriod = o.m_hbPeriod;

    return *this;
  }

  //------------------------------------------------------------------------------------------------------------------//

  ShmemInstanceInfo::~ShmemInstanceInfo() noexcept
  {
    if (m_hbThread.joinable())
    {
      preStopHeartbeat();
      stopHeartbeat();
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ShmemInstanceInfo::startHeartbeat()
  {
    assert(m_infoPtr);

    if (m_hbThread.joinable())
      throw std::runtime_error("Heartbeat already started,");

    m_hbLoopRunning.store(true, std::memory_order_release);

    m_hbThread = std::thread(&ShmemInstanceInfo::heartbeatLoop, this);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ShmemInstanceInfo::preStopHeartbeat()
  {
    assert(m_infoPtr);

    if (m_hbThread.joinable())
    {
      m_hbLoopRunning.store(false, std::memory_order_release);
      m_hbIntervalSleep.interrupt();
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ShmemInstanceInfo::stopHeartbeat()
  {
    assert(m_infoPtr);

    if (m_hbThread.joinable())
      m_hbThread.join();
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ShmemInstanceInfo::heartbeatLoop()
  {
    while (m_hbLoopRunning.load(std::memory_order_relaxed))
    {
      m_infoPtr->heartbeatTime.store(Clock::nonBulletNow().time_since_epoch().count(), std::memory_order_relaxed);
      m_hbIntervalSleep.sleepFor(
          std::chrono::milliseconds(m_hbPeriod), [this] { return !m_hbLoopRunning.load(std::memory_order_relaxed); });
    }
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
