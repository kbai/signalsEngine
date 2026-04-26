#pragma once

#include <cstdint>

using SigFileMagic = uint64_t;

constexpr SigFileMagic SIG_FILE_MAGIC = 0x75fa4aa5fefe0004;
constexpr SigFileMagic CG_SIG_FILE_MAGIC = 0x76fa4aa5fefe0004;
