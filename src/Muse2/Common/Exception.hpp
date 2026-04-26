#pragma once

#include <Muse2/Util/Exception.hpp>

#include <exception>
#include <string>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  class Exception : public std::exception
  {
  public:
    const char* what() const noexcept override { return m_str.c_str(); }
    const std::string& str() const noexcept { return m_str; }

  protected:
    Exception() = default;

    explicit Exception(const std::string_view& err) noexcept
    {
      try
      {
        m_str = std::string(err.data(), err.size());
      }
      catch (...)
      { /* suppress */
      }
    }

    std::string m_str;
  };

  //------------------------------------------------------------------------------------------------------------------//

  template <typename Traits>
  class ExceptionT : public Exception
  {
  public:
    ExceptionT() noexcept : Exception(Traits::DEFAULT_MSG) {}
    explicit ExceptionT(const std::string_view& err) noexcept : Exception(err) {}
  };

  //------------------------------------------------------------------------------------------------------------------//

  struct ConfigExceptionTraits
  {
    static constexpr auto DEFAULT_MSG = "Configuration error - see log.";
  };

  using ConfigException = ExceptionT<ConfigExceptionTraits>;

  //------------------------------------------------------------------------------------------------------------------//

  struct RuntimeExceptionTraits
  {
    static constexpr auto DEFAULT_MSG = "Runtime error - see log.";
  };

  using RuntimeException = ExceptionT<RuntimeExceptionTraits>;

  //------------------------------------------------------------------------------------------------------------------//

  struct SymConverterExceptionTraits
  {
    static constexpr auto DEFAULT_MSG = "Symbology conversion error.";
  };

  using SymConverterException = ExceptionT<SymConverterExceptionTraits>;

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define RETHROW_EX_XML(exception, ExceptionType, msg, ...)                                                             \
  {                                                                                                                    \
    std::stringstream _ss;                                                                                             \
    ::muse2::XMLConfig::errorPrefix(_ss, __VA_ARGS__) << STACK_MSG(msg, (exception).what());                           \
    throw ExceptionType(_ss.str());                                                                                    \
  }

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define THROW_CONFIG_EX(msg) THROW_EX(::muse2::ConfigException, msg)

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define THROW_CONFIG_EX_XML(msg, ...) THROW_EX_XML(::muse2::ConfigException, msg, __VA_ARGS__)

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define RETHROW_CONFIG_EX(exception, msg) RETHROW_EX(exception, ::muse2::ConfigException, msg)

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define RETHROW_CONFIG_EX_XML(exception, msg, ...) RETHROW_EX_XML(ex, ::muse2::ConfigException, msg, __VA_ARGS__)
