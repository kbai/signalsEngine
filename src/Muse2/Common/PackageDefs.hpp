#pragma once

#include <cstdint>


namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  using VersionPart = uint32_t;

  struct Version
  {
    VersionPart major;
    VersionPart minor;
    VersionPart patch;
  };

  constexpr Version MUSE2_VERSION = { 0, 71, 0 };
  constexpr auto MUSE2_VERSION_STR = "0.71.0";
  constexpr auto MUSE2_BUILD_TYPE = "RelWithDebInfo";
  constexpr auto MUSE2_INSTALL_PYTHON_LIB_DIR = "python";

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
