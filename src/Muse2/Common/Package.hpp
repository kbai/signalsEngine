#pragma once

#include <Muse2/Common/PackageDefs.hpp>

#include <filesystem>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  std::filesystem::path getPackageDir();
  std::filesystem::path getPythonLibDir();
  std::filesystem::path getHomeDir();

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
