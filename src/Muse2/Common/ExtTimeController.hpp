#pragma once

#include <cstdint>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  struct ExtTimeController
  {
    int64_t timeToProcess;
    int64_t cycleToProcess;
    int64_t nextWakeupTime;
    int64_t cycleProcessed;
  };

  //------------------------------------------------------------------------------------------------------------------//
} // namespace muse2
#pragma once
