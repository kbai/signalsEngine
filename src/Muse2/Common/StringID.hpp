#pragma once

#include <Muse2/Util/Hash.hpp>

#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string_view>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  template <typename Traits>
  struct StringID
  {
    static constexpr std::size_t MAX_LEN = Traits::MAX_LEN;

    constexpr StringID() : str{} { }

    explicit constexpr StringID(char c) : str{} { str[0] = c; }

    // NOLINTNEXTLINE(google-explicit-constructor)
    constexpr StringID(const char* s) : str{}
    {
      if (s)
      {
        for (std::size_t i = 0; i < MAX_LEN && s[i]; i++)
          str[i] = s[i];
      }
    }

    constexpr StringID(const char* s, char sep) : str{}
    {
      if (s)
      {
        for (std::size_t i = 0; i < MAX_LEN && s[i] && s[i] != sep; i++)
          str[i] = s[i];
      }
    }

    // NOLINTNEXTLINE(google-explicit-constructor)
    constexpr StringID(std::nullptr_t) : str{} {}

    // NOLINTNEXTLINE(google-explicit-constructor)
    constexpr StringID(const std::string_view& sv) : str{}
    {
      auto size = std::min(sv.size(), MAX_LEN);

      for (std::size_t i = 0; i < size; i++)
        str[i] = sv[i];
    }

    // NOLINTNEXTLINE(google-explicit-constructor)
    constexpr StringID(const std::string& sv) : str{}
    {
      auto cstr = sv.c_str();

      for (std::size_t i = 0; i < MAX_LEN && cstr[i]; i++)
        str[i] = cstr[i];
    }

    /**
     * Copy characters from s until a groupSep character is encountered.
     *
     * @param s
     * @param groupSep
     */
    StringID(const StringID& s, char groupSep) : str{}
    {
      for (std::size_t i = 0; s.str[i] != groupSep && s.str[i] != '\0' && i < MAX_LEN; i++)
        str[i] = s.str[i];
    }

    char& operator[](std::size_t i) { return str[i]; }

    const char& operator[](std::size_t i) const { return str[i]; }

    StringID& operator=(char c) noexcept
    {
      clear();
      str[0] = c;
      return *this;
    }

    StringID& operator=(const char* s) noexcept
    {
      clear();
      std::strncpy(str, s, MAX_LEN);
      return *this;
    }

    StringID& operator=(const std::string_view& s) noexcept
    {
      clear();
      memcpy(str, s.data(), std::min(s.size(), MAX_LEN));
      return *this;
    }

    StringID& operator=(const std::string& s) noexcept
    {
      clear();
      memcpy(str, s.data(), std::min(s.size(), MAX_LEN));
      return *this;
    }

    bool operator==(const StringID& o) const noexcept
    {
      auto arr = reinterpret_cast<const uint64_t*>(str);    // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
      auto arr1 = reinterpret_cast<const uint64_t*>(o.str); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)

      for (std::size_t i = 0; i < sizeof(StringID) / sizeof(uint64_t); i++)
      {
        if (arr[i] != arr1[i])
          return false;
      }

      return true;
    }

    bool operator!=(const StringID& o) const noexcept { return !(*this == o); }

    bool operator==(const char* s) const noexcept { return strcmp(str, s) == 0; }

    //bool operator!=(const char* s) const noexcept { return !(*this == s); }

    bool operator<(const StringID& o) const noexcept
    {
      auto arr = reinterpret_cast<const uint64_t*>(str);    // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
      auto arr1 = reinterpret_cast<const uint64_t*>(o.str); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)

      for (std::size_t i = 0; i < sizeof(StringID) / sizeof(uint64_t); i++)
      {
        if (arr[i] < arr1[i])
          return true;
        else if (arr[i] > arr1[i])
          return false;
      }

      return false;
    }

    StringID& operator+=(const StringID& s)
    {
      auto i = strlen(str);
      std::size_t j = 0;

      while (s.str[j] && i < MAX_LEN)
        str[i++] = s.str[j++];

      return *this;
    }

    StringID& operator+=(char c)
    {
      const auto i = strlen(str);

      if (i < MAX_LEN)
        str[i] = c;

      return *this;
    }

    StringID& operator+=(const std::string& s)
    {
      auto i = strlen(str);
      auto p = s.c_str();
      std::size_t j = 0;

      while (p[j] && i < MAX_LEN)
        str[i++] = p[j++];

      return *this;
    }

    std::size_t hash() const noexcept
    {
      auto arr = reinterpret_cast<const uint64_t*>(str); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)

      std::size_t h = 0;

      for (std::size_t i = 0; i < sizeof(StringID) / sizeof(uint64_t); i++)
        util::hashCombine(h, arr[i]);

      return h;
    }

    constexpr void clear()
    {
      auto arr = reinterpret_cast<uint64_t*>(str); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)

      for (std::size_t i = 0; i < sizeof(StringID) / sizeof(uint64_t); i++)
        arr[i] = 0;
    }

    bool empty() const { 
     
      return str[0] == '\0'; }

    /*bool ok() const
    {
      return str[0] != '\0';
    }*/

    operator bool() const { return !empty(); } // NOLINT(google-explicit-constructor)

    operator bool() { return !empty(); }

    operator const char*() const { return str; }

    operator char*() { return str; }

    alignas(uint64_t) char str[MAX_LEN + 1];

    static_assert((MAX_LEN + 1) % sizeof(uint64_t) == 0);
  };

  //------------------------------------------------------------------------------------------------------------------//

  template <typename Traits>
  std::ostream& operator<<(std::ostream& os, const ::muse2::StringID<Traits>& s)
  {
//gcc bug workaround (https://gcc.gnu.org/bugzilla//show_bug.cgi?id=88059)
//Note: not needed for clang
#if !__clang__
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wstringop-overflow="
#endif // !__clang__
    os << s.str;
#if !__clang__
#pragma GCC diagnostic pop
#endif // !__clang__
    return os;
  }

  template <typename Traits>
  std::istream& operator>>(std::istream& is, ::muse2::StringID<Traits>& s)
  {
    is.getline(s.str, ::muse2::StringID<Traits>::MAX_LEN + 1);
    s.str[is.gcount()] = '\0';
    return is;
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2

//--------------------------------------------------------------------------------------------------------------------//

namespace std
{
  //------------------------------------------------------------------------------------------------------------------//

  template <typename Traits>
  struct hash<::muse2::StringID<Traits>>
  {
    std::size_t operator()(const ::muse2::StringID<Traits>& s) const noexcept { return s.hash(); }
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace std
