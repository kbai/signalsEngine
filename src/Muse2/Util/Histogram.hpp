#pragma once

#include "Opt.hpp"

#include <gsl/gsl>

#include <array>
#include <chrono>
#include <cstdint>
#include <sstream>
#include <string>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  template <uint64_t START_NS = 0, uint64_t BUCKET_SIZE_NS = 1000, uint64_t BUCKET_COUNT = 100//

  template <uint64_t START_NS = 0, uint64_t BUCKET_SIZE_NS = 1000, uint64_t BUCKET_COUNT = 100>
  class Histogram
  {
  public:
    using BasicStats = std::tuple<double /*min*/, double /*max*/, double /*avg*/>;

    Histogram() { std::fill(m_histogramValues.begin(), m_histogramValues.end(), 0UL); }

    uint64_t getTotalCount() const { return m_totalCount.load(std::memory_order_relaxed); }

    void addSample(int64_t latencyNs)
    {
      m_totalCount.fetch_add(1, std::memory_order_relaxed);
      m_sumNs.fetch_add(latencyNs, std::memory_order_relaxed);

      if (latencyNs < m_minNs.load(std::memory_order_relaxed))
      {
        m_minNs.store(latencyNs, std::memory_order_relaxed);
      }
      if (latencyNs > m_maxNs.load(std::memory_order_relaxed))
      {
        m_maxNs.store(latencyNs, std::memory_order_relaxed);
      }

      const auto index = (latencyNs - static_cast<int64_t>(START_NS)) / static_cast<int64_t>(BUCKET_SIZE_NS);

      if (_likely(index >= 0 && index < static_cast<int64_t>(BUCKET_COUNT)))
      {
        gsl::at(m_histogramValues, index).fetch_add(1, std::memory_order_relaxed);
      }
      else
      {
        if (index < 0)
        {
          gsl::at(m_histogramValues, 0).fetch_add(1, std::memory_order_relaxed);
        }
        else
        {
          gsl::at(m_histogramValues, (BUCKET_COUNT - 1)).fetch_add(1, std::memory_order_relaxed);
        }
      }
    }

    template <typename TDuration>
    void addSample(TDuration latency)
    {
      addSample(std::chrono::duration_cast<std::chrono::duration<int64_t, std::nano>>(latency).count());
    }

    [[nodiscard]] BasicStats getBasicStats(bool reportInUs = true) const
    {
      if (_unlikely(m_totalCount.load(std::memory_order_relaxed) == 0))
      {
        return std::make_tuple(0.0, 0.0, 0.0);
      }

      auto convertFactor = int64_t{1};
      if (reportInUs)
      {
        convertFactor = 1000;
      }

      auto min = static_cast<double>(m_minNs.load(std::memory_order_relaxed)) / convertFactor;
      auto max = static_cast<double>(m_maxNs.load(std::memory_order_relaxed)) / convertFactor;
      auto avg = (static_cast<double>(m_sumNs.load(std::memory_order_relaxed))
                     / m_totalCount.load(std::memory_order_relaxed))
          / convertFactor;

      return std::make_tuple(min, max, avg);
    }

    std::string report(const std::string& context, bool reset = false, bool reportInUs = true, bool isFreqDistr = false)
    {
      auto totalCount = m_totalCount.load(std::memory_order_relaxed);

      if (_unlikely(totalCount) == 0)
      {
        return std::string{"Total count == 0"};
      }

      auto unit = std::string{"ns"};
      auto convertFactor = int64_t{1};
      if (reportInUs)
      {
        unit = std::string{"us"};
        convertFactor = 1000;
      }

      auto bs = getBasicStats(reportInUs);

      std::vector<double> percentiles = {50.0, 60.0, 70.0, 80.0, 90.0, 95.0, 99.0, 99.9, 99.99};
      std::vector<uint64_t> latencies;
      latencies.resize(percentiles.size());
      std::fill(latencies.begin(), latencies.end(), std::numeric_limits<uint64_t>::max());

      uint64_t cummulateCount{0};
      for (auto i = size_t{0}; i < m_histogramValues.size(); ++i)
      {
        auto currentCount = gsl::at(m_histogramValues, i).load(std::memory_order_relaxed);
        if (currentCount == 0)
        {
          gsl::at(m_histogramValues, i).store(cummulateCount, std::memory_order_relaxed);
          continue;
        }

        cummulateCount += currentCount;
        gsl::at(m_histogramValues, i).store(cummulateCount, std::memory_order_relaxed);
        double percentile = (static_cast<double>(cummulateCount) * 100.0) / static_cast<double>(totalCount);

        for (auto j = size_t{0}; j < percentiles.size(); ++j)
        {
          if (gsl::at(latencies, j) == std::numeric_limits<uint64_t>::max())
          {
            if (gsl::at(percentiles, j) < percentile)
            {
              gsl::at(latencies, j) = i;
            }
          }
        }
      }

      auto ss = std::ostringstream{};

      ss << context << " STATISTICS in " << unit << "\n";
      ss << "Basic:\n  samples: " << totalCount << "\n  min: " << std::get<0>(bs) << "\n  max: " << std::get<1>(bs)
         << "\n  avg: " << std::get<2>(bs);

      ss << "\nKey Percentiles: ";
      for (auto i = size_t{0}; i < percentiles.size(); ++i)
      {
        auto latency = gsl::at(latencies, i);
        auto begin = latency;
        /*if (i != 0)
          ss << ", ";*/
        ss << "\n  P" << gsl::at(percentiles, i) << ": "
           << (begin + BUCKET_SIZE_NS / static_cast<double>(convertFactor) / 2.0) << unit;
      }

      if (isFreqDistr)
      {
        ss << "\nFrequency Distribution:\n";
        auto prevSum = uint64_t{0};
        for (auto i = size_t{0}; i < m_histogramValues.size(); ++i)
        {
          auto currentSum = gsl::at(m_histogramValues, i).load(std::memory_order_relaxed);
          double percentile = (static_cast<double>(currentSum) * 100.0) / static_cast<double>(totalCount);
          auto currentCount = currentSum - prevSum;
          prevSum = currentSum;

          if (currentCount == 0)
          {
            continue;
          }

          auto begin = ((i * BUCKET_SIZE_NS) + START_NS) / convertFactor;
          auto end = begin + (BUCKET_SIZE_NS / convertFactor);

          ss << "[" << begin << "," << end << ")" << unit << "=" << currentCount << ":" << percentile;
          if (i < m_histogramValues.size() - 1)
          {
            ss << " - ";
          }
        }
      }

      if (reset)
      {
        for (auto it = m_histogramValues.begin(); it != m_histogramValues.end(); it++)
        {
          it->store(0UL, std::memory_order_relaxed);
        }
        m_minNs.store(std::numeric_limits<int64_t>::max(), std::memory_order_relaxed);
        m_maxNs.store(std::numeric_limits<int64_t>::min(), std::memory_order_relaxed);
        m_sumNs.store(0, std::memory_order_relaxed);
        m_totalCount.store(0, std::memory_order_relaxed);
      }

      ss << "\n===============================================";

      return ss.str();
    }

  private:
    std::array<std::atomic<int64_t> /*count*/, BUCKET_COUNT> m_histogramValues;
    std::atomic<int64_t> m_minNs{std::numeric_limits<int64_t>::max()};
    std::atomic<int64_t> m_maxNs{std::numeric_limits<int64_t>::min()};
    std::atomic<int64_t> m_sumNs{0};
    std::atomic<uint64_t> m_totalCount{0};
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::util
