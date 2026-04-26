#include "DateTime.hpp"

#include <date/date.h>

#include <iomanip>

namespace
{
  const std::regex TIME_REGEX(R"((\d{1,2}):(\d{2})(?::(\d{2})(?:\.(\d{3}))?)?)");

  constexpr uint64_t S_DIV[10] = {1000000000, 100000000, 10000000, 1000000, 100000, 10000, 1000, 100, 10, 1};
} // end namespace

//-------------------------------------------------------------------------------------------------------------------//

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  const int TimeShift::X_INDEX = std::ios_base::xalloc();
  const int PrintDate::X_INDEX = std::ios_base::xalloc();
  const int SubSecondDigits::X_INDEX = std::ios_base::xalloc();

  //------------------------------------------------------------------------------------------------------------------//

  std::string expandFormatString(const std::string_view& tstr, const Date& date)
  {
    std::stringstream ss;

    ss << std::setfill('0') << std::right;

    const auto tstrSize = tstr.size();
    for (std::size_t i = 0; i < tstrSize; i++)
    {
      if (tstr[i] == '%')
      {
        ++i;
        if (i == tstrSize)
          throw std::runtime_error("Incomplete format string.");

        switch (tstr[i])
        {
          case 'Y': ss << std::setw(4) << int(date.year()); break;
          case 'm':
          {
            ss << std::setw(2) << unsigned(date.month());
            break;
          }
          case 'd':
          {
            ss << std::setw(2) << unsigned(date.day());
            break;
          }
          case 'F':
          {
            ss << std::setw(4) << int(date.year()) << '.' << std::setw(2) << unsigned(date.month()) << '.'
               << std::setw(2) << unsigned(date.day());
            break;
          }
          case '%': ss << '%'; break;
          default:
          {
            std::stringstream err;
            err << "Unexpected format string '%" << tstr[i] << "'.";
            throw std::runtime_error(err.str());
          }
        }
      }
      else
      {
        ss << tstr[i];
      }
    }

    return ss.str();
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const NanoTimestamp& inTs)
  {
    auto ts = inTs + Clock::Duration(os.iword(TimeShift::X_INDEX));

    auto f = os.fill();
    os << std::setfill('0') << std::right;

    auto daypoint = date::floor<date::days>(ts);

    if (os.iword(PrintDate::X_INDEX))
    {
      auto ymd = date::year_month_day(daypoint);

      os << int(ymd.year()) << '-' << std::setw(2) << unsigned(ymd.month()) << '-' << std::setw(2)
         << unsigned(ymd.day()) << ' ';
    }

    os << date::make_time(ts - daypoint) << std::setfill(f);

    return os;
  }

  //-------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const Date& date)
  {
    auto f = os.fill();

    os << std::setfill('0') << std::right << std::setw(4) << int(date.year()) << '-' << std::setw(2)
       << unsigned(date.month()) << '-' << std::setw(2) << unsigned(date.day()) << std::setfill(f);

    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::istream& operator>>(std::istream& is, Date& date)
  {
    constexpr std::size_t N = 11;
    char buf[N];

    is.getline(buf, N);

    int year{0};
    unsigned month{0U}, day{0U};

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg, cert-err34-c)
    if (!is || sscanf(buf, "%i-%u-%u", &year, &month, &day) != 3)
      is.setstate(std::ios_base::failbit);

    date = muse2::Date(date::year(year), date::month(month), date::day(day));

    if (!date.ok())
      is.setstate(std::ios_base::failbit);

    return is;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const TimeOfDay& tod)
  {
    constexpr uint32_t MAX_SUBSECOND_DIGITS = 9;

    uint32_t subSecondDigits = SubSecondDigits::getSubSecondDigits(os);
    subSecondDigits = std::min(subSecondDigits, MAX_SUBSECOND_DIGITS);

    auto f = os.fill();

    os << std::setfill('0') << std::right << std::setw(2) << tod.hours().count() << ':' << std::setw(2)
       << tod.minutes().count() << ':' << std::setw(2) << tod.seconds().count();

    if (subSecondDigits)
      os << '.' << std::setw(subSecondDigits) << (tod.subseconds().count() / S_DIV[subSecondDigits]);

    os << std::setfill(f);

    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::istream& operator>>(std::istream& is, TimeOfDay& tod)
  {
    constexpr std::size_t N = 19;
    char buf[N];

    is.getline(buf, N);

    if (is)
    {
      std::cmatch p;

      if (std::regex_match(buf, p, TIME_REGEX))
      {
        std::chrono::nanoseconds n = std::chrono::hours(std::strtol(p[1].str().c_str(), nullptr, 10))
            + std::chrono::minutes(std::strtol(p[2].str().c_str(), nullptr, 10));

        const auto& secStr = p[3].str();

        if (!secStr.empty())
        {
          n += std::chrono::seconds(std::strtol(secStr.c_str(), nullptr, 10));

          const auto& milliStr = p[4].str();

          if (!milliStr.empty())
            n += std::chrono::milliseconds(std::strtol(milliStr.c_str(), nullptr, 10));
        }

        tod = TimeOfDay(n);
      }
      else
      {
        is.setstate(std::ios_base::failbit);
      }
    }

    return is;
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
