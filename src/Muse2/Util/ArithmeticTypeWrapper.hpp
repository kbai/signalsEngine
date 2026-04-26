#pragma once

#include <functional>
#include <limits>
#include <type_traits>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  template <typename TTraits>
  class ArithmeticTypeWrapper
  {
    static_assert(std::is_arithmetic_v<typename TTraits::ValueType>);

  public:
    using ValueType = typename TTraits::ValueType;

    static constexpr auto UNDEFINED_VALUE = TTraits::UNDEFINED_VALUE;
    static const ArithmeticTypeWrapper UNDEFINED;

    constexpr ArithmeticTypeWrapper() = default;
    constexpr ArithmeticTypeWrapper(const ArithmeticTypeWrapper&) = default;
    constexpr ArithmeticTypeWrapper(ArithmeticTypeWrapper&&) noexcept = default;

    template <typename TT>
    constexpr ArithmeticTypeWrapper(const TT& value) // NOLINT(google-explicit-constructor)
      : m_value(value)
    {}

    ~ArithmeticTypeWrapper() = default;

    ArithmeticTypeWrapper& operator=(const ArithmeticTypeWrapper&) = default;
    ArithmeticTypeWrapper& operator=(ArithmeticTypeWrapper&&) noexcept = default;

    bool ok() const { return m_value != UNDEFINED_VALUE; }

    constexpr operator ValueType() const { return m_value; } // NOLINT(google-explicit-constructor)

    const ValueType& get() const { return m_value; }
    ValueType& get() { return m_value; }

    ArithmeticTypeWrapper operator+() const { return *this; }

    ArithmeticTypeWrapper operator-() const { return ArithmeticTypeWrapper(-m_value); }

    ArithmeticTypeWrapper operator~() const { return ArithmeticTypeWrapper(~m_value); }

    bool operator!() const { return !m_value; }

    ArithmeticTypeWrapper& operator++()
    {
      ++m_value;
      return *this;
    }

    ArithmeticTypeWrapper operator++(int) & // NOLINT(cert-dcl21-cpp)
    {
      ArithmeticTypeWrapper ret(m_value);
      ++m_value;
      return ret;
    }

    ArithmeticTypeWrapper& operator--()
    {
      --m_value;
      return *this;
    }

    ArithmeticTypeWrapper operator--(int) & // NOLINT(cert-dcl21-cpp)
    {
      ArithmeticTypeWrapper ret(m_value);
      --m_value;
      return ret;
    }

    // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define DEFINE_WRAPPER_COMPASSIGN_OP(Op)                                                                               \
  template <typename TT>                                                                                               \
  ArithmeticTypeWrapper operator Op(const TT& rhs)                                                                     \
  {                                                                                                                    \
    m_value Op rhs;                                                                                                    \
    return *this;                                                                                                      \
  }                                                                                                                    \
  ArithmeticTypeWrapper operator Op(const ArithmeticTypeWrapper& rhs)                                                  \
  {                                                                                                                    \
    m_value Op rhs.m_value;                                                                                            \
    return *this;                                                                                                      \
  }

    DEFINE_WRAPPER_COMPASSIGN_OP(+=)
    DEFINE_WRAPPER_COMPASSIGN_OP(-=)
    DEFINE_WRAPPER_COMPASSIGN_OP(*=)
    DEFINE_WRAPPER_COMPASSIGN_OP(/=)
    DEFINE_WRAPPER_COMPASSIGN_OP(%=)
    DEFINE_WRAPPER_COMPASSIGN_OP(<<=)
    DEFINE_WRAPPER_COMPASSIGN_OP(>>=)
    DEFINE_WRAPPER_COMPASSIGN_OP(&=)
    DEFINE_WRAPPER_COMPASSIGN_OP(|=)
    DEFINE_WRAPPER_COMPASSIGN_OP(^=)

#undef DEFINE_WRAPPER_COMPASSIGN_OP

  private:
    ValueType m_value;
  };

  //------------------------------------------------------------------------------------------------------------------//

  template <typename Traits>
  const ArithmeticTypeWrapper<Traits> ArithmeticTypeWrapper<Traits>::UNDEFINED{Traits::UNDEFINED_VALUE};

#if 0
  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define DEFINE_WRAPPER_OP(Op)                                                                                          \
  template <typename Traits, typename TT>                                                                              \
  constexpr ArithmeticTypeWrapper<Traits> operator Op(const ArithmeticTypeWrapper<Traits>& lhs, const TT& rhs)         \
  {                                                                                                                    \
    return ArithmeticTypeWrapper<Traits>(lhs.get() Op rhs);                                                            \
  }                                                                                                                    \
  template <typename Traits, typename TT>                                                                              \
  constexpr ArithmeticTypeWrapper<Traits> operator Op(const TT& lhs, const ArithmeticTypeWrapper<Traits>& rhs)         \
  {                                                                                                                    \
    return ArithmeticTypeWrapper<Traits>(lhs Op rhs.get());                                                            \
  }                                                                                                                    \
  template <typename Traits>                                                                                           \
  constexpr ArithmeticTypeWrapper<Traits> operator Op(                                                                 \
      const ArithmeticTypeWrapper<Traits>& lhs, const ArithmeticTypeWrapper<Traits>& rhs)                              \
  {                                                                                                                    \
    return ArithmeticTypeWrapper<Traits>(lhs.get() Op rhs.get());                                                      \
  }
#endif

  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define DEFINE_WRAPPER_OP(Op)                                                                                          \
  template <typename Traits>                                                                                           \
  constexpr ArithmeticTypeWrapper<Traits> operator Op(                                                                 \
      const ArithmeticTypeWrapper<Traits>& lhs, const ArithmeticTypeWrapper<Traits>& rhs)                              \
  {                                                                                                                    \
    return ArithmeticTypeWrapper<Traits>(lhs.get() Op rhs.get());                                                      \
  }

#if 0
  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define DEFINE_BOOL_WRAPPER_OP(Op)                                                                                     \
  template <typename Traits, typename TT>                                                                              \
  constexpr bool operator Op(const ArithmeticTypeWrapper<Traits>& lhs, const TT& rhs)                                  \
  {                                                                                                                    \
    return lhs.get() Op rhs;                                                                                           \
  }                                                                                                                    \
  template <typename Traits, typename TT>                                                                              \
  constexpr bool operator Op(const TT& lhs, const ArithmeticTypeWrapper<Traits>& rhs)                                  \
  {                                                                                                                    \
    return lhs Op rhs.get();                                                                                           \
  }                                                                                                                    \
  template <typename Traits>                                                                                           \
  constexpr bool operator Op(const ArithmeticTypeWrapper<Traits>& lhs, const ArithmeticTypeWrapper<Traits>& rhs)       \
  {                                                                                                                    \
    return lhs.get() Op rhs.get();                                                                                     \
  }
#endif

  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define DEFINE_BOOL_WRAPPER_OP(Op)                                                                                     \
  template <typename Traits>                                                                                           \
  constexpr bool operator Op(const ArithmeticTypeWrapper<Traits>& lhs, const ArithmeticTypeWrapper<Traits>& rhs)       \
  {                                                                                                                    \
    return lhs.get() Op rhs.get();                                                                                     \
  }

  DEFINE_WRAPPER_OP(+)
  DEFINE_WRAPPER_OP(-)
  DEFINE_WRAPPER_OP(*)
  DEFINE_WRAPPER_OP(/)
  DEFINE_WRAPPER_OP(&)
  DEFINE_WRAPPER_OP(|)
  DEFINE_WRAPPER_OP(^)
  //DEFINE_WRAPPER_OP(<<)
  //DEFINE_WRAPPER_OP(>>)

  DEFINE_BOOL_WRAPPER_OP(==)
  DEFINE_BOOL_WRAPPER_OP(!=)
  DEFINE_BOOL_WRAPPER_OP(>)
  DEFINE_BOOL_WRAPPER_OP(>=)
  DEFINE_BOOL_WRAPPER_OP(<)
  DEFINE_BOOL_WRAPPER_OP(<=)
  DEFINE_BOOL_WRAPPER_OP(&&)
  DEFINE_BOOL_WRAPPER_OP(||)

#undef DEFINE_WRAPPER_OP
#undef DEFINE_BOOL_WRAPPER_OP

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::util

//-------------------------------------------------------------------------------------------------------------------//

namespace std
{
  template <typename TTraits>
  class numeric_limits<::muse2::util::ArithmeticTypeWrapper<TTraits>>
    : public numeric_limits<typename TTraits::ValueType>
  {};

  //------------------------------------------------------------------------------------------------------------------//


  template <typename TTraits>
  struct hash<::muse2::util::ArithmeticTypeWrapper<TTraits>> : std::hash<typename TTraits::ValueType>
  {};

  //------------------------------------------------------------------------------------------------------------------//

} // end namespace std

//-------------------------------------------------------------------------------------------------------------------//
