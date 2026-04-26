#pragma once

#include <cstdlib>
#include <functional>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//



  template <typename T>
  inline void hashCombine(std::size_t& seed, const T& v)
  {
    std::hash<T> hasher;
    seed ^= hasher(v) + 0x9e3779b9 + (seed << 6) + (seed >> 2); // NOLINT(hicpp-signed-bitwise)
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::util
