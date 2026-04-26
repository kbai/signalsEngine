#include "Package.hpp"

#include <Muse2/Util/Sys.hpp>

#include <pwd.h>
#include <sys/types.h>
#include <unistd.h>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  std::filesystem::path getPackageDir()
  {
    auto p = util::getThisExecDir();

    p /= "..";

    return std::filesystem::weakly_canonical(p);
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::filesystem::path getPythonLibDir()
  {
    auto p = getPackageDir();
    p /= MUSE2_INSTALL_PYTHON_LIB_DIR;
    return std::filesystem::weakly_canonical(p);
  }

  //------------------------------------------------------------------------------------------------------------------//

  /**
   * Thread unsafe!
   * @return
   */
  std::filesystem::path getHomeDir()
  {
    const char* homedir;

    if ((homedir = ::getenv("HOME")) == nullptr)
      homedir = ::getpwuid(::getuid())->pw_dir;

    return homedir;
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
