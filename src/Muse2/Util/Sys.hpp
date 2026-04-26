#pragma once

#include <filesystem>
#include <string>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  void setThreadName(const char* name);
  inline void setThreadName(const std::string& name) { setThreadName(name.c_str()); }
  void setThreadAffinity(int cpu);
  std::filesystem::path getThisExecDir();

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::util
