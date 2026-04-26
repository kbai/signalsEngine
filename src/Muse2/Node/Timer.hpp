#pragma once

#include <Muse2/Common/Exception.hpp>
#include <Muse2/Common/NodeBase.hpp>

#include <Muse2/StdSig/TimerSignal.hpp>
#include <Muse2/Util/Sys.hpp>

#include <atomic>
#include <condition_variable>
#include <thread>

namespace muse2::comp
{
    template <typename TKeyTraits>
    class Timer final : public NodeBase
    {
    public:
        Timer(Engine &engine, const tinyxml2::XMLElement &config);
        void startTx() final;
        void preStopTx() final;
        void stopTx() final;

    private:
        struct SymbolInfo
        {
            SymbolVenueIndex symbolVenueIndex;
            std::chrono::nanoseconds period;
            Clock::TimePoint nextFireTime;
        };

        struct ThreadInfo
        {
            std::mutex mutex;
            std::condition_variable cv;
        };

        std::atomic_bool m_running = false;
        std::vector<std::vector<SymbolInfo>> m_threadSymbolInfos;
        bool m_busyWait;
        uint32_t m_threadCount;
        std::vector<int> m_cpus;
        SigName m_sigName;
        PubHandle<TimerSignal> m_pubHandle;
        NanoTimestamp m_startTime;
        NanoTimestamp m_endTime;
        SigStreamHandle m_sigStream;
        std::vector<std::thread> m_threads;
        std::vector<std::unique_ptr<ThreadInfo>> m_threadInfos;

#ifdef COMP_TIME_MEASURE_LATENCY
        // Latency
        uint64_t m_cumLatency = 0;
        uint64_t m_cumTimes = 0;
#endif // COMP_TIMER_MEASURE_LATENCY

        std::vector<SymbolInfo> createPeriodList_Simple(Clock::Duration period);
        std::vector<SymbolInfo> parseTableBasedPeriodsConfig(const tinyxml2::XMLElement &config);
        template <typename TTableKeyTraits>
        std::vector<SymbolInfo> createPeriodList_TableBased(Clock::Duration minPeriod, Clock::Duration maxPeriod, TimeUnit<int64_t, std::nano> timeUnit, const TableSpec &tableSpec);
        template <typename WaitFunc>
        void run(std::vector<SymbolInfo> &symbolInfos, int cpu, uint32_t index, WaitFunc waitFunc);
        void runBulletTime();
    };

    template <class TKeyTraits>
    Timer<TKeyTraits>::Timer(Engine &engine, const tinyxml2::XMLElement &config) : NodeBase(engine, config)
    {
        constexpr auto ATTR_START = "Start";
        constexpr auto ATTR_END = "End";
        constexpr auto ATTR_CPU = "CPU";
        constexpr auto ATTR_PERIOD = "Period";
        constexpr auto ATTR_THREAD_COUNT = "Threads";
        constexpr auto ELEM_PERIOD = "Period";

        std::string cpu;
        Clock::Duration period;
        TimeOfDay startTime, endTime;

        XMLConfig::parseAttribute(config, "OutputSig", m_sigName, SigName("Timer"));
        XMLConfig::parseAttribute(config, "BUsyWait", m_busyWait, false);

        bool haveStartTime = XMLConfig::parseAttribute(config, ATTR_START, startTime, TimeOfDay(std::chrono::seconds(0)));
        bool haveEndTime = XMLConfig::parseAttribute(config, ATTR_END, endTime, TimeOfDay(std::chrono::seconds(0)));
        XMLConfig::parseAttribute(config, ATTR_THREAD_COUNT, m_threadCount, uint32_t(1));
        XMLConfig::parseAttribute(config, ATTR_CPU, cpu, std::string());
        bool haveSimplePeriod = XMLConfig::parseAttribute(config, ATTR_PERIOD, period, Clock::Duration());

        if (m_engine.isBulletTime() && (!haveStartTime || !haveEndTime))
        {
            THROW_CONFIG_EX_XML(
                "Attribute " << ATTR_START << " and " << ATTR_END << " are required when running in bullet-time mode.", config);
        }

        if (haveStartTime)
            m_startTime = m_engine.getClock().startOfDay() + startTime.to_duration() - m_engine.getOutputTimeShift();
        else
            m_startTime = NanoTimestamp::min();

        if (haveEndTime)
            m_endTime = m_engine.getClock().startOfDay() + endTime.to_duration() - m_engine.getOutputTimeShift();
        else
            m_endTime = NanoTimestamp::max();

        if (m_startTime >= m_endTime)
        {
            THROW_CONFIG_EX_XML("end time must be later than start time", config);
        }

        if (m_engine.isBulletTime() && m_threadCount > 1)
        {
            LOG4CXX_INFO(m_logger, "Attribute" << ATTR_THREAD_COUNT << " is ignored in bullet-time mode.");
            m_threadCount = 1;
        }

        if (!cpu.empty())
        {
            if (!m_engine.isBulletTime())
            {
                try
                {
                    m_cpus = util::splitString<int>(cpu, ",", true, true);
                }
                catch (...)
                {
                    THROW_CONFIG_EX_XML("Attribute " << ATTR_CPU << "has invalid value", config);
                }

                if (m_cpus.size() != m_threadCount)
                {
                    THROW_CONFIG_EX_XML("Wrong number of CPUs specified (expected " << m_threadCount << ").", config);
                }
            }
            else
            {
                LOG4CXX_INFO(m_logger, ATTR_CPU << " setting is ignored in bullet time mode");
            }
        }

        auto tablePeriodConfigElemPtr = config.FirstChildElement(ELEM_PERIOD);
        XMLConfig::markProcessed(tablePeriodConfigElemPtr);

        if (!tablePeriodConfigElemPtr && !haveSimplePeriod)
        {
            THROW_CONFIG_EX_XML(
                "Either element <" << ELEM_PERIOD << "> or attribute " << ATTR_PERIOD << " must be specified.", config);
        }
        if (tablePeriodConfigElemPtr && haveSimplePeriod)
        {
            THROW_CONFIG_EX_XML(
                "Both element <" << ELEM_PERIOD << "> and attribute " << ATTR_PERIOD << " cannot be specified at the same time.", config);
        }
        std::vector<SymbolInfo> symbolInfos;
        if (haveSimplePeriod)
        {
            symbolInfos = createPeriodList_Simple(period);
        }
        else if (tablePeriodConfigElemPtr)
        {
            if constexpr (std::is_void_v<TKeyTraits> == false)
                symbolInfos = parseTableBasedPeriodsConfig(*tablePeriodConfigElemPtr);
            else
                THROW_CONFIG_EX_XML("Timer must have attribute" << ATTR_PERIOD << ".", config);
        }
        else
        {
            assert(0);
        }

        LOG4CXX_INFO(m_logger, symbolInfos.size() << "symbols/venues.");

        std::sort(symbolInfos.begin(), symbolInfos.end(), [](const auto &s1, const auto &s2)
                  { return s1.period < s2.period; });

        m_threadSymbolInfos.resize(m_threadCount);
        std::for_each(m_threadSymbolInfos.begin(), m_threadSymbolInfos.end(), [this, &symbolInfos](auto &v)
                      { v.reserve(symbolInfos.size() / this->m_threadCount + 1); });
        std::size_t i = 0;
        std::for_each(symbolInfos.begin(), symbolInfos.end(), [this, &i](const auto &si)
                      {
            this->m_threadSymbolInfos[i].push_back(si);
            i = (i+1)% this->m_threadCount; });

        if (m_engine.isBulletTime())
        {
            m_sigStream = m_engine.registerSigStream(m_name);
        }
        m_pubHandle = registerSignal<TimerSignal>(m_sigName);
    }

    template <class TKeyTraits>
    std::vector<typename Timer<TKeyTraits>::SymbolInfo> Timer<TKeyTraits>::createPeriodList_Simple(Clock::Duration period)
    {
        std::vector<SymbolInfo> symbolInfos;

        if constexpr (std::is_void_v<TKeyTraits>)
        {
            symbolInfos.resize(m_threadCount, {SymbolVenueIndex::UNDEFINED, period});
        }
        else
        {
            auto &symbolTable = m_engine.getSymbolTable();
            const auto capacity = symbolTable.template getCapacity<TKeyTraits>();
            symbolInfos.reserve(capacity);
            SymbolVenueIndex symbolVenueIndex;
            for (typename TKeyTraits::IndexType i = 0; i < capacity; ++i)
            {
                if constexpr (std::is_same_v<TKeyTraits, SymbolVenueTraits>)
                    symbolVenueIndex = i;
                else if constexpr (std::is_same_v<TKeyTraits, SymbolTraits>)
                    symbolVenueIndex = symbolTable.toSymbolVenueIndex(i, 0);
                else
                    static_assert(util::ALWAYS_FALSE_V<TKeyTraits>);
                symbolInfos.push_back({symbolVenueIndex, period});
            }
        }
        return symbolInfos;
    }

    template <class TKeyTraits>
    std::vector<typename Timer<TKeyTraits>::SymbolInfo> Timer<TKeyTraits>::parseTableBasedPeriodsConfig(
        const tinyxml2::XMLElement &config)
    {
        constexpr auto ATTR_TABLE = "Table";
        constexpr auto ATTR_TIME_UNIT = "TimeUnit";
        constexpr auto ATTR_MIN_PERIOD = "MinPeriod";
        constexpr auto ATTR_MAX_PERIOD = "MaxPeriod";

        TableSpec tableSpec;
        Clock::Duration minPeriod, maxPeriod;
        TimeUnit<int64_t, std::nano> fileTimeUint;

        XMLConfig::parseAttribute(config, ATTR_TABLE, tableSpec);
        XMLConfig::parseAttribute(config, ATTR_TIME_UNIT, fileTimeUint, TimeUnit<int64_t, std::nano>(std::chrono::seconds(1)));
        XMLConfig::parseAttribute(config, ATTR_MIN_PERIOD, minPeriod, Clock::Duration::min());
        XMLConfig::parseAttribute(config, ATTR_MAX_PERIOD, maxPeriod, Clock::Duration::max());

        if (minPeriod > maxPeriod)
        {
            THROW_CONFIG_EX_XML(ATTR_MIN_PERIOD << "cannot be greater than " << ATTR_MAX_PERIOD << ".", config);
        }

        if constexpr (std::is_same_v<TKeyTraits, SymbolVenueTraits>)
        {
            if (m_engine.isTableIndexed<SymbolVenueTraits>(tableSpec.tableName))
                return createPeriodList_TableBased<SymbolVenueTraits>(minPeriod, maxPeriod, fileTimeUint, tableSpec);
            else if (m_engine.isTableIndexed<SymbolTraits>(tableSpec.tableName))
                return createPeriodList_TableBased<SymbolTraits>(minPeriod, maxPeriod, fileTimeUint, tableSpec);
            else
                THROW_CONFIG_EX_XML("Table" << tableSpec.tableName << " must be indexed by SymbolVenue or Symbol.", config);
        }
        else if constexpr (std::is_same_v<TKeyTraits, SymbolTraits>)
        {
            if (m_engine.isTableIndexed<SymbolTraits>(tableSpec.tableName))
                return createPeriodList_TableBased<SymbolTraits>(minPeriod, maxPeriod, fileTimeUint, tableSpec);

            else
                THROW_CONFIG_EX_XML("Table " << tableSpec.tableName << "muse be indexed by Symbol.", config);
        }
        else
        {
            static_assert(util::ALWAYS_FALSE_V<TKeyTraits>);
        }
    }

    template <class TKeyTraits>
    template <typename TTableKeyTraits>
    std::vector<typename Timer<TKeyTraits>::SymbolInfo> Timer<TKeyTraits>::createPeriodList_TableBased(
        Clock::Duration minPeriod, Clock::Duration maxPeriod, TimeUnit<int64_t, std::nano> timeUnit, const TableSpec &tableSpec)
    {
        auto &symbolTable = m_engine.getSymbolTable();
        auto periodsColumn = m_engine.getIndexedTable<TTableKeyTraits>(tableSpec.tableName).template getColumnHandle<double>(tableSpec);

        std::vector<SymbolInfo> symbolInfos;

        const auto capacity = symbolTable.template getCapacity<TKeyTraits>();
        symbolInfos.reserve(capacity);

        for (typename TKeyTraits::IndexType i = 0; i < capacity; ++i)
        {
            SymbolVenueIndex symbolVenueIndex;
            if constexpr (std::is_same_v<TKeyTraits, SymbolVenueTraits>)
                symbolVenueIndex = i;
            else if constexpr (std::is_same_v<TKeyTraits, SymbolTraits>)
                symbolVenueIndex = symbolTable.toSymbolVenueIndex(i, 0);
            else
                static_assert(util::ALWAYS_FALSE_V<TKeyTraits>);
            auto tablePeriod = periodsColumn[symbolTable.template toIndex<TTableKeyTraits>(symbolVenueIndex)];

            if (tablePeriod > 0.0)
            {
                auto period = std::chrono::duration_cast<Clock::Duration>(timeUnit * tablePeriod);
                period = std::max(period, minPeriod);
                period = std::min(period, maxPeriod);

                symbolInfos.push_back({symbolVenueIndex, period});
            }
        }
        return symbolInfos;
    }

    template <class TKeyTraits>
    void Timer<TKeyTraits>::startTx()
    {
        m_running.store(true, std::memory_order_release);
        if (!m_engine.isBulletTime())
        {
            m_threads.reserve(m_threadCount);
            if (m_busyWait)
            {
                auto waitFunc = [this](const Clock::TimePoint &timePoint)
                {
                    while (m_running.load(std::memory_order_relaxed) && timePoint > Clock::nonBulletNow())
                        __asm volatile("pause" ::
                                           : "memory");
                };

                for (uint32_t i = 0; i < m_threadCount; ++i)
                {
                    m_threads.emplace_back(&Timer::run<decltype(waitFunc)>, this, std::ref(m_threadSymbolInfos[i]),
                                           m_cpus.empty() ? -1 : m_cpus[i], i, waitFunc);
                }
            }

            else
            {
                m_threadInfos.reserve(m_threadCount);

                for (uint32_t i = 0; i < m_threadCount; ++i)
                {
                    m_threadInfos.emplace_back(std::make_unique<ThreadInfo>());
                    auto &ti = *m_threadInfos.back();

                    auto waitFunc = [this, &ti](const Clock::TimePoint &timePoint)
                    {
                        std::unique_lock lock(ti.mutex);
                        ti.cv.wait_until(lock, timePoint, [this]()
                                         { return !this->m_running.load(std::memory_order_relaxed); });
                    };

                    m_threads.emplace_back(&Timer::run<decltype(waitFunc)>, this, std::ref(m_threadSymbolInfos[i]),
                                           m_cpus.empty() ? -1 : m_cpus[i], i, waitFunc);
                }
            }
        }
        else
        {
            m_threads.reserve(1);
            m_threads.emplace_back(&Timer::runBulletTime, this);
        }
    }

    template <class TKeyTraits>
    void Timer<TKeyTraits>::preStopTx()
    {
        m_running = false;

        std::for_each(m_threadInfos.begin(), m_threadInfos.end(), [](auto &tiPtr)
                      { tiPtr->cv.notify_one(); });
    }

    template <class TKeyTraits>
    void Timer<TKeyTraits>::stopTx()
    {
        std::for_each(m_threads.begin(), m_threads.end(), [](auto &thread)
                      {
            if (thread.joinable())
            thread.join(); });
#ifdef COMP_TIMER_MEASURE_LATENCY
        LOG4CXX_INFO(m_logger, "Latency: \n Samples: " << m_cumTimes << ", latency: " << (m_cumTimes ? (m_cumLatency / m_cumTimes) : 0)
                                                       << "us");
#endif // COMP_TIMER_MEASURE_LATENCY
    }

    template <class TKeyTraits>
    template <typename WaitFunc>
    void Timer<TKeyTraits>::run(
        std::vector<typename Timer<TKeyTraits>::SymbolInfo> &symbolInfos, int cpu, uint32_t index, WaitFunc waitFunc)
    {
        std::stringstream ss;
        ss << m_name << "-" << index;
        const std::string threadName = ss.str();
        util::setThreadName(threadName);

        try
        {
            util::setThreadAffinity(cpu);
        }
        catch (const std::exception &ex)
        {
            LOG4CXX_ERROR(m_logger, STACK_MSG("Could not bind Timer thread to core" << cpu << ".", ex.what()));
        }

        auto &symbolTable = m_engine.getSymbolTable();

        auto now = Clock::nonBulletNow();
        // std::cout << now << std::endl;
        Clock::TimePoint nextFireTime;

        if (m_startTime > now)
        {
            nextFireTime = m_startTime;
        }
        else
        {
            constexpr std::chrono::milliseconds DELAY(100);
            nextFireTime = now + DELAY;
        }

        std::for_each(symbolInfos.begin(), symbolInfos.end(), [&](auto &si)
                      { si.nextFireTime = nextFireTime; });

        while (m_running.load(std::memory_order_relaxed) && nextFireTime <= m_endTime)
        {
            auto sigPtr = m_alloc.makeShared<comp::TimerSignal>(Clock::nonBulletNow(), Clock::Duration(0));

            waitFunc(nextFireTime);

            nextFireTime = Clock::TimePoint::max();

#ifdef COMP_TIMER_MEASURE_LATENCY
            struct timeval tv1, tv2;
            gettimeofday(&tv1, NULL);
#endif
            now = Clock::nonBulletNow();

            std::for_each(
                symbolInfos.begin(), symbolInfos.end(), [&](auto &si)
                {
                    if (!si.symbolVenueIndex.ok() || symbolTable.isSet(si.symbolVenueIndex))
                    {
                        if (si.nextFireTime <= now)
                        {
                            sigPtr->h.time = now;
                            sigPtr->period = si.period;
                            m_pubHandle.publish(si.symbolVenueIndex, sigPtr);

                            si.nextFireTime += si.period;
                            now = Clock::nonBulletNow();
                        }

                        nextFireTime = std::min(nextFireTime, si.nextFireTime);
                    } });
#ifdef COMP_TIMER_MEASURE_LAENCY
            gettimeofday(&tv2, NULL);
            m_cumLatency += uint64_t(tv2.tv_sec) * 1000000 + tv2.tv_usec - (uint64_t(tv1.tv_sec) * 1000000 + tv1.tv_usec);
            m_cumTimes++;
#endif
        }
        LOG4CXX_INFO(m_logger, "Timer Thread Ended");
    }

    template <class TKeyTraits>
    void Timer<TKeyTraits>::runBulletTime()
    {
        util::setThreadName(m_name);

        auto nextFireTime = m_startTime;
        auto now = m_startTime;

        std::for_each(m_threadSymbolInfos[0].begin(), m_threadSymbolInfos[0].end(), [&](auto &si)
                      { si.nextFireTime = nextFireTime; });

        while (true)
        {
            auto sigPtr = m_alloc.makeShared<comp::TimerSignal>(nextFireTime);

            now = nextFireTime;
            nextFireTime = Clock::TimePoint::max();

#ifdef COMP_TIMER_MEASURE_LATENCY
            struct timeval tv1, tv2;
            gettimeofday(&tv1, NULL);
#endif

            std::for_each(m_threadSymbolInfos[0].begin(), m_threadSymbolInfos[0].end(), [&](auto &si)
                          {
                    if(si.nextFireTime <= now)
                    {
                        sigPtr->period = si.period;
                        m_pubHandle.publish(si.symbolVenueIndex, sigPtr, m_sigStream);
                        si.nextFireTime += si.period;
                    }

                    nextFireTime = std::min(nextFireTime, si.nextFireTime); });

#ifdef COMP_TIMER_MEASURE_LAENCY
            gettimeofday(&tv2, NULL);
            m_cumLatency += uint64_t(tv2.tv_sec) * 1000000 + tv2.tv_usec - (uint64_t(tv1.tv_sec) * 1000000 + tv1.tv_usec);
            m_cumTimes++;
#endif

            now = nextFireTime;

            if (!m_running.load(std::memory_order_relaxed) || nextFireTime > m_endTime)
                break;
        }
        m_engine.closeSigStream(m_sigStream);
    }
}
