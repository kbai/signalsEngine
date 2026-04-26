#pragma once

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define _likely(x) __builtin_expect(!!(x), 1)
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define _unlikely(x) __builtin_expect(!!(x), 0)
