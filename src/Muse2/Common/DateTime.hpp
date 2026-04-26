#pragma once

#include <date/date.h>

#include <chrono>
#include <cstdint>
#include <iostream>
#include <regex>
#include <sys/time.h>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  constexpr int64_t NANOS_IN_MICROSECOND = 1000;
  constexpr int64_t NANOS_IN_MILLISECOND = 1000 * NANOS_IN_MICROSECOND;
  constexpr int64_t NANOS_IN_SECOND = 1000 * NANOS_IN_MILLISECOND;
  constexpr int64_t NANOS_IN_MINUTE = 60 * NANOS_IN_SECOND;
  constexpr int64_t NANOS_IN_HOURS = 60 * NANOS_IN_MINUTE;
  constexpr int64_t NANOS_IN_DAY = 24 * NANOS_IN_HOURS;

  //------------------------------------------------------------------------------------------------------------------//

  using Date = date::year_month_day;
  using TimeOfDay = date::time_of_day<std::chrono::nanoseconds>;

  //------------------------------------------------------------------------------------------------------------------//

  class Clock
  {
  public:
    using rep = int64_t;
    using period = std::nano;
    using duration = std::chrono::duration<rep, period>;
    using Duration = duration;
    using time_point = std::chrono::time_point<std::chrono::system_clock, Duration>;
    using TimePoint = time_point;

    static constexpr bool is_steady = false; // NOLINT(readability-identifier-naming)

    static TimePoint nonBulletNow()
    {
      ::timespec ts;
      ::clock_gettime(CLOCK_REALTIME, &ts);
      return TimePoint(Duration(int64_t(ts.tv_sec) * 1'000'000'000L + ts.tv_nsec));
    }

    Clock(bool isBulletTime, TimePoint startOfDay) : m_isBulletTime(isBulletTime), m_startOfDay(startOfDay) {}
    ~Clock() = default;
    Clock(const Clock&) = delete;
    Clock(Clock&&) = delete;

    Clock& operator=(const Clock&) = delete;
    Clock& operator=(Clock&&) = delete;

    TimePoint now() const noexcept {return (!m_isBulletTime) ? nonBulletNow() : m_bulletTime;}

    TimePoint startOfDay() const noexcept { return m_startOfDay; }

    void setBulletTime(time_point bulletTime) { m_bulletTime = bulletTime; }

  private:
    bool m_isBulletTime;
    TimePoint m_bulletTime;
    TimePoint m_startOfDay;
  };

  //------------------------------------------------------------------------------------------------------------------//

  using NanoDuration = Clock::Duration;
  using NanoTimestamp = Clock::TimePoint;

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TRep, typename TPeriod = std::ratio<1>>
  struct TimeUnit : public std::chrono::duration<TRep, TPeriod>
  {
    constexpr TimeUnit() = default;

    template <typename TRep2>
    constexpr explicit TimeUnit(const TRep2& rep) : std::chrono::duration<TRep, TPeriod>(rep)
    {}

    template <typename TRep2, typename TPeriod2>
    constexpr TimeUnit(const std::chrono::duration<TRep2, TPeriod2>& d) // NOLINT(google-explicit-constructor)
      : std::chrono::duration<TRep, TPeriod>(d)
    {}

    TimeUnit(const TimeUnit&) = default;
    TimeUnit(TimeUnit&&) noexcept = default;

    ~TimeUnit() = default;

    TimeUnit& operator=(const TimeUnit&) = default;
    TimeUnit& operator=(TimeUnit&&) noexcept = default;
  };

  //------------------------------------------------------------------------------------------------------------------//

  class TimeShift
  {
  public:
    static const int X_INDEX;

    template <typename TRep, typename TPeriod>
    TimeShift(std::chrono::duration<TRep, TPeriod> shift) // NOLINT(google-explicit-constructor)
      : m_shift(std::chrono::duration_cast<Clock::Duration>(shift))
    {}

    TimeShift(const TimeShift&) = default;
    TimeShift(TimeShift&&) noexcept = default;
    ~TimeShift() = default;

    TimeShift& operator=(const TimeShift&) = default;
    TimeShift& operator=(TimeShift&&) noexcept = default;

  private:
    Clock::Duration m_shift;

    friend std::ostream& operator<<(std::ostream& os, const TimeShift& o)
    {
      os.iword(X_INDEX) = o.m_shift.count();
      return os;
    }
  };

  class PrintDate
  {
  public:
    static const int X_INDEX;

    // NOLINTNEXTLINE(google-explicit-constructor)
    PrintDate(bool printDate) : m_printDate(printDate) {}
    PrintDate(const PrintDate&) = default;
    PrintDate(PrintDate&&) = default;
    ~PrintDate() = default;

    PrintDate& operator=(const PrintDate&) = default;
    PrintDate& operator=(PrintDate&&) = default;

  private:
    bool m_printDate;

    friend std::ostream& operator<<(std::ostream& os, const PrintDate& o)
    {
      os.iword(X_INDEX) = bool(o.m_printDate);
      return os;
    }
  };

  class SubSecondDigits
  {
  public:
    static constexpr uint32_t DEFAULT = 3;

    static uint32_t getSubSecondDigits(std::ostream& os) { return os.iword(X_INDEX) & DEFAULT; }

    static void setSubSecondDigits(std::ostream& os, uint32_t digits) { os.iword(X_INDEX) = int(digits) - DEFAULT; }

    // NOLINTNEXTLINE(google-explicit-constructor)
    SubSecondDigits(uint32_t n) : m_n(std::min(n, uint32_t(9))) {}
    SubSecondDigits(const SubSecondDigits&) = default;
    SubSecondDigits(SubSecondDigits&&) = default;
    ~SubSecondDigits() = default;

    SubSecondDigits& operator=(const SubSecondDigits&) = default;
    SubSecondDigits& operator=(SubSecondDigits&&) = default;

  private:
    static const int X_INDEX;

    uint32_t m_n;

    friend std::ostream& operator<<(std::ostream& os, const SubSecondDigits& o)
    {
      setSubSecondDigits(os, o.m_n);
      return os;
    }
  };

  //------------------------------------------------------------------------------------------------------------------//

  std::string expandFormatString(const std::string_view& tstr, const Date& date);

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const NanoTimestamp&);
  std::ostream& operator<<(std::ostream& os, const Date&);
  std::istream& operator>>(std::istream& is, Date&);
  std::ostream& operator<<(std::ostream& os, const TimeOfDay&);
  std::istream& operator>>(std::istream& is, TimeOfDay&);

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TRep, typename TPeriod>
  std::istream& operator>>(std::istream& is, std::chrono::duration<TRep, TPeriod>& d)
  {
    static const std::regex durationRegex(R"(((?:\d*\.)?\d+)\s*([a-z]*))");

    constexpr std::size_t N = 32;
    char buf[N];

    is.getline(buf, N);

    if (std::cmatch p; is && std::regex_match(buf, p, durationRegex))
    {
      auto m = atof(p[1].str().c_str()); // NOLINT(cert-err34-c)
      const auto dim = p[2].str();
      int64_t mult = 0;

      if (dim == "ns")
        mult = 1;
      else if (dim == "us")
        mult = 1'000;
      else if (dim == "ms")
        mult = 1'000'000;
      else if (dim == "s")
        mult = 1'000'000'000;
      else if (dim == "m")
        mult = 60'000'000'000;
      else if (dim == "h")
        mult = 3'600'000'000'000;
      else
        is.setstate(std::ios_base::failbit);

      if (mult)
        d = TimeUnit<TRep, TPeriod>(std::chrono::duration_cast<std::chrono::duration<TRep, TPeriod>>(
            std::chrono::nanoseconds(int64_t(m * mult))));
    }
    else
    {
      is.setstate(std::ios_base::failbit);
    }

    return is;
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TRep, typename TPeriod>
  std::ostream& operator<<(std::ostream& os, const std::chrono::duration<TRep, TPeriod>& d)
  {
    os << d.count();

    if constexpr (std::is_same_v<TPeriod, std::nano>)
      os << "ns";
    else if constexpr (std::is_same_v<TPeriod, std::micro>)
      os << "us";
    else if constexpr (std::is_same_v<TPeriod, std::milli>)
      os << "ms";
    else if constexpr (std::is_same_v<TPeriod, std::ratio<1>>)
      os << "s";
    else if constexpr (std::is_same_v<TPeriod, std::ratio<60>>)
      os << "m";
    else if constexpr (std::is_same_v<TPeriod, std::ratio<3600>>)
      os << "h";
    else
      os << "<unknown>";

    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TRep, typename TPeriod>
  std::istream& operator>>(std::istream& is, TimeUnit<TRep, TPeriod>& d)
  {
    static const std::regex timeUnitRegex(R"(((?:\d*\.)?\d+)?\s*([a-z]+))");

    constexpr std::size_t N = 32;
    char buf[N];

    is.getline(buf, N);

    if (std::cmatch p; is && std::regex_match(buf, p, timeUnitRegex))
    {
      const auto nStr = p[1].str();
      double m = (nStr.empty()) ? 1.0 : atof(nStr.c_str()); // NOLINT(cert-err34-c)
      const auto dim = p[2].str();
      int64_t mult = 0;

      if (dim == "ns")
        mult = 1;
      else if (dim == "us")
        mult = 1'000;
      else if (dim == "ms")
        mult = 1'000'000;
      else if (dim == "s")
        mult = 1'000'000'000;
      else if (dim == "m")
        mult = 60'000'000'000;
      else if (dim == "h")
        mult = 3'600'000'000'000;
      else
        is.setstate(std::ios_base::failbit);

      if (mult)
        d = TimeUnit<TRep, TPeriod>(std::chrono::duration_cast<std::chrono::duration<TRep, TPeriod>>(
            std::chrono::nanoseconds(int64_t(m * mult))));
    }
    else
    {
      is.setstate(std::ios_base::failbit);
    }

    return is;
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2

//-------------------------------------------------------------------------------------------------------------------//

using muse2::operator<<; // NOLINT(google-global-names-in-headers)
using muse2::operator>>; // NOLINT(google-global-names-in-headers)

//-------------------------------------------------------------------------------------------------------------------//
