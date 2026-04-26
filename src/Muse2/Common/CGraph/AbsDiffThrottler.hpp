#pragma once

#include <Muse2/Common/DateTime.hpp>

#include <Muse2/Util/Opt.hpp>

#include <cmath>

namespace muse2::cg
{
  //------------------------------------------------------------------------------------------------------------------//

  class AbsDiffThrottler
  {
  public:
    inline explicit AbsDiffThrottler(double minAboluteDiff) : m_minAboluteDiff(minAboluteDiff)
    {
      // This only works when NaN are working as expected.
      static_assert(std::numeric_limits<double>::has_quiet_NaN);

      // Bug in gcc prevent using static_assert() below, so using run-time assert().
      // NOLINTNEXTLINE
      assert((std::numeric_limits<double>::quiet_NaN() < 0) == false
          && (std::numeric_limits<double>::quiet_NaN() >= 0) == false);
    }

    inline bool operator()(NanoTimestamp, double value) noexcept
    {
      if (_unlikely(std::fabs(value - m_prevValue) < m_minAboluteDiff))
      {
        return false;
      }
      else
      {
        m_prevValue = value;
        return true;
      }
    }

  private:
    const double m_minAboluteDiff;
    double m_prevValue = std::numeric_limits<double>::quiet_NaN();
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::cg