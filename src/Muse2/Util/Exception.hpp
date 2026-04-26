#pragma once

#include <sstream>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define STACK_MSG(topmsg, bottommsg) topmsg << "\n  " << bottommsg

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define THROW_EX(ExceptionType, msg)                                                                                   \
  {                                                                                                                    \
    std::stringstream _ss;                                                                                             \
    _ss << msg; /* NOLINT(bugprone-macro-parentheses) */                                                               \
    throw ExceptionType(_ss.str());                                                                                    \
  }

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define THROW_EX_XML(ExceptionType, msg, ...)                                                                          \
  {                                                                                                                    \
    std::stringstream _ss;                                                                                             \
    ::muse2::XMLConfig::errorPrefix(_ss, __VA_ARGS__) << msg; /* NOLINT(bugprone-macro-parentheses) */                 \
    throw ExceptionType(_ss.str());                                                                                    \
  }

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define RETHROW_EX(exception, ExceptionType, msg)                                                                      \
  {                                                                                                                    \
    std::stringstream _ss;                                                                                             \
    _ss << STACK_MSG(msg, (exception).what()); /* NOLINT(bugprone-macro-parentheses) */                                \
    throw ExceptionType(_ss.str());                                                                                    \
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::util
