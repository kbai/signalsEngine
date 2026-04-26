#include "Sys.hpp"

#include "Exception.hpp"

#include <cstring>
#include <exception>

#include <sched.h>
#include <unistd.h>

#include <linux/limits.h>

#include <sys/prctl.h>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  void setThreadName(const char* name)
  {
    prctl(PR_SET_NAME, name, 0, 0, 0); // NOLINT
  }

  //------------------------------------------------------------------------------------------------------------------//

  void setThreadAffinity(int cpu)
  {
    if (cpu >= 0)
    {
      cpu_set_t set;
      CPU_ZERO(&set);
      CPU_SET(cpu, &set);

      if (::sched_setaffinity(0, sizeof(set), &set))
      {
        THROW_EX(std::runtime_error, std::strerror(errno));
      }
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::filesystem::path getThisExecDir()
  {
    char buf[PATH_MAX + 1];

    auto len = ::readlink("/proc/self/exe", buf, sizeof(buf) - 1); // NOLINT

    if (len > 0)
    {
      buf[len] = '\0'; // NOLINT
      return std::filesystem::path(buf).parent_path();
    }
    else
    {
      throw std::runtime_error("Cannot get path to this executable.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::util
