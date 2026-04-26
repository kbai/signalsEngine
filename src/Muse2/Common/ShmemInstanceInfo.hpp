#pragma once

#include "DateTime.hpp"

#include <Muse2/Common/PackageDefs.hpp>

#include <Muse2/Util/Misc.hpp>
#include <Muse2/Util/ShmemTypes.hpp>

#include <boost/interprocess/mapped_region.hpp>

#include <atomic>
#include <chrono>
#include <thread>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  using util::Local, util::SharedNew, util::SharedResume, util::SharedAttach;

  class ShmemInstanceInfo
  {
  public:
    using Magic = uint64_t;
    constexpr static Magic MAGIC = 0xab63bcfa459090cd;

    ShmemInstanceInfo() = default;

    ShmemInstanceInfo(SharedNew, const std::string_view& instance, std::chrono::minutes utcOffset,
        std::chrono::milliseconds hbPeriod, bool failIfExists);

    ShmemInstanceInfo(SharedResume, const std::string_view& instance, std::chrono::minutes utcOffset,
        std::chrono::milliseconds hbPeriod);

    ShmemInstanceInfo(SharedAttach, const std::string_view& instance);

    ShmemInstanceInfo(const ShmemInstanceInfo&) = delete;

    ShmemInstanceInfo(ShmemInstanceInfo&&) noexcept;

    ~ShmemInstanceInfo() noexcept;

    bool isInitialized() const { return m_infoPtr; }

    ShmemInstanceInfo& operator=(const ShmemInstanceInfo& o) = delete;

    ShmemInstanceInfo& operator=(ShmemInstanceInfo&& o) noexcept;

    void startHeartbeat();
    void preStopHeartbeat();
    void stopHeartbeat();

    Version getVersion() const
    {
      assert(m_infoPtr);
      return m_infoPtr->version;
    }

    Clock::TimePoint getStartTime() const
    {
      assert(m_infoPtr);
      return m_infoPtr->startTime;
    }

    std::chrono::milliseconds getHeartbeatPeriod() const { return m_hbPeriod; }

    std::chrono::minutes getUtcOffset() const
    {
      assert(m_infoPtr);
      return std::chrono::minutes(m_infoPtr->utcOffsetMin);
    }

    Clock::TimePoint getHeartbeatTime() const
    {
      assert(m_infoPtr);
      return Clock::TimePoint{Clock::Duration{m_infoPtr->heartbeatTime.load(std::memory_order_relaxed)}};
    }

  private:
    struct InstanceInfo
    {
      Magic magic;
      Version version;
      std::chrono::duration<int32_t, std::milli> heartbeatPeriodMs;
      std::chrono::duration<int32_t, std::ratio<60>> utcOffsetMin;
      Clock::TimePoint startTime;
      std::atomic<int64_t> heartbeatTime;
    };

    static std::string buildShmemName(const std::string_view& instance);

    std::atomic<bool> m_hbLoopRunning = false;
    InstanceInfo* m_infoPtr = nullptr;
    boost::interprocess::mapped_region m_shmRegion;
    std::chrono::milliseconds m_hbPeriod{0};
    std::thread m_hbThread;
    util::Sleep m_hbIntervalSleep;

    void heartbeatLoop();
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
