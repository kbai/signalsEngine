#pragma once

namespace muse2::cg
{
  //------------------------------------------------------------------------------------------------------------------//

  class NonThrottler
  {
  public:
    NonThrottler() = default;
    inline bool operator()(NanoTimestamp, double) const noexcept { return true; }
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::cg