#pragma once

#include "DateTime.hpp"
#include "SymbolTypes.hpp"

#include <cstdint>
#include <initializer_list>
#include <regex>
#include <string_view>
#include <variant>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  struct SigTypeStringIDTraits
  {
    static constexpr std::size_t MAX_LEN = 15;
  };

  using SigType = StringID<SigTypeStringIDTraits>;

  struct SigNameStringIDTraits
  {
    static constexpr std::size_t MAX_LEN = 31;
  };

  using SigName = StringID<SigNameStringIDTraits>;

  constexpr SigName SIGNAME_WILDCARD = "*";

  using SigNames = std::vector<SigName>; //?
  using SigTypes = std::vector<SigType>; //?

  constexpr char SIGNAL_SYMBOL_SEPARATOR = ':';

  using SigTypeID = uint16_t;
  constexpr SigTypeID INVALID_SIG_TYPE_ID = std::numeric_limits<SigTypeID>::max();

  //------------------------------------------------------------------------------------------------------------------//

  using SigVersion = uint32_t;
  using SigCSVHeadersList = std::initializer_list<std::string_view>;

  //------------------------------------------------------------------------------------------------------------------//

  using SigSize = uint32_t;
  using SigDim = uint32_t;
  using SigDimCount = uint16_t;
  using SigDims = std::vector<SigDim>;

  //------------------------------------------------------------------------------------------------------------------//

  struct SigSpec
  {
    SigName name;
    SigType type;
    SigDims dims;
  };

  //------------------------------------------------------------------------------------------------------------------//

  class SigNameOrRegex
  {
  public:
    using RegexString = std::tuple<std::regex, std::string>;

    SigNameOrRegex() = default;
    SigNameOrRegex(const SigName& sigName) // NOLINT(google-explicit-constructor)
      : m_data(sigName)
    {}
    SigNameOrRegex(const RegexString& regexString) // NOLINT(google-explicit-constructor)
      : m_data(regexString)
    {}
    SigNameOrRegex(const SigNameOrRegex&) = default;
    SigNameOrRegex(SigNameOrRegex&&) = default;
    ~SigNameOrRegex() = default;

    SigNameOrRegex& operator=(const SigName& sigName)
    {
      m_data = sigName;
      return *this;
    }

    SigNameOrRegex& operator=(const RegexString& regexString)
    {
      m_data = regexString;
      return *this;
    }

    SigNameOrRegex& operator=(RegexString&& regexString)
    {
      m_data = std::move(regexString);
      return *this;
    }

    SigNameOrRegex& operator=(const SigNameOrRegex& o) = default;
    SigNameOrRegex& operator=(SigNameOrRegex&& o) = default;

    bool holdsSigName() const { return std::holds_alternative<SigName>(m_data); }

    bool holdsRegex() const { return std::holds_alternative<RegexString>(m_data); }

    const SigName* getSigName() const { return std::get_if<SigName>(&m_data); }

    const std::regex* getRegex() const;
    const std::string* getRegexStr() const;

    /**
     * Determines if the specified signal names matches the signal name or regex contained in this object.
     *
     * @param sigName Signal name.
     * @return true if a match exists, false otherwise.
     */
    bool match(const SigName& sigName) const;

    /**
     * Determines if the specified signal names matches the signal name or regex contained in this object.
     * If a match exists and this object contains a regex then performs substitutions in outStringTemplate
     * using captured groups and writes the resulting string into outString.
     * If a match exists but this object does not contain a regex then outStringTemplate is copies into
     * outString verbatim.
     *
     * @param sigName Signal name.
     * @param outStringTemplate Template string.
     * @param outString Result string.
     * @return true if a match exists, false otherwise.
     */
    bool match(const SigName& sigName, const std::string_view& outStringTemplate, std::string& outString) const;

    bool isWildcard() const;

  private:
    std::variant<SigName, RegexString> m_data;
  };

  //------------------------------------------------------------------------------------------------------------------//

  struct SigSym
  {
    SigNameOrRegex sigNameOrRegex;
    SymbolVenue symbolVenue;
  };

  //------------------------------------------------------------------------------------------------------------------//

  struct SigSymIndex
  {
    SigSymIndex() = default;

    SigSymIndex(const SigName& sigName, SymbolVenueIndex symbolVenueIndex)
      : sigName(sigName), symbolVenueIndex(symbolVenueIndex)
    {}

    bool operator==(const SigSymIndex& o) const
    {
      return sigName == o.sigName && symbolVenueIndex == o.symbolVenueIndex;
    }

    std::size_t hash() const noexcept
    {
      std::size_t h = 0;
      util::hashCombine(h, sigName);
      util::hashCombine(h, symbolVenueIndex.get());
      return h;
    }

    SigName sigName;
    SymbolVenueIndex symbolVenueIndex = SymbolVenueIndex::UNDEFINED;
  };

  //------------------------------------------------------------------------------------------------------------------//

  class SigHeaderOnly
  {};

  struct SigHeader
  {
    SigHeader() = default;
    SigHeader(SigTypeID typeId, NanoTimestamp time, SigSize sigSize) : time(time), sigSize(sigSize), typeId(typeId) {}
    SigHeader(SigHeaderOnly, NanoTimestamp time) : time(time), sigSize(sizeof(SigHeader)), _headerOnly(true) {}

    NanoTimestamp time;
    SigSize sigSize;
    uint8_t _headerOnly = false; // NOLINT(readability-identifier-naming)
    uint8_t unused = 0;
    SigTypeID typeId = INVALID_SIG_TYPE_ID;
  };

  bool operator==(const SigHeader& o1, const SigHeader& o2);

  static_assert(std::is_standard_layout_v<SigHeader> && std::is_trivially_copyable_v<SigHeader>);

  //------------------------------------------------------------------------------------------------------------------//

  /**
   * Signal test.
   * A type is a "signal" if it has member h of type SigHeader and it's the first member of the class.
   * @tparam T - type to be tested
   */
  template <typename T, typename = void>
  struct IsSignal : std::false_type
  {};

  template <typename T>
  struct IsSignal<T, std::enable_if_t<std::is_same_v<decltype(T::h), SigHeader> && offsetof(T, h) == 0>>
    : std::true_type
  {};

  template <typename T>
  inline constexpr bool IsSignal_v = IsSignal<T>::value; // NOLINT(readability-identifier-naming)

  template <typename T, typename = void>
  struct IsSignalOrHeader : std::false_type
  {};

  template <typename T>
  struct IsSignalOrHeader<T, std::enable_if_t<IsSignal_v<T> || std::is_same_v<T, SigHeader>>> : std::true_type
  {};

  template <typename T>
  inline constexpr bool IsSignalOrHeader_v = IsSignalOrHeader<T>::value; // NOLINT(readability-identifier-naming)

  
  std::ostream& operator<<(std::ostream& , const SigNameOrRegex&);
  bool parseSigNameOrRegex(char*, SigNameOrRegex&);
  std::istream& operator>>(std::istream&,  SigNameOrRegex&);
  std::istream& operator>>(std::istream&,  SigSym&);


  template <typename TSig>
  struct ScalarSignal
  {
    static constexpr SigDimCount DIMS = 0;
    static constexpr SigSize getSigSize() {return sizeof(TSig); }
    static constexpr SigSize getSigSize(const SigDims&) {return getSigSize(); }
    static constexpr SigSize getSigSize(const SigHeader&) {return getSigSize();}
  };

  struct SigTypeInfo;
  const SigTypeInfo& resolveMaxSigSize(const SigType& sigType, SigSize& maxSigSize);
  std::vector<const SigTypeInfo*> resolveMaxSigSize(std::vector<SigSpec>& sigSpecs);
}



namespace std
{
  //------------------------------------------------------------------------------------------------------------------//

  template <>
  struct hash<::muse2::SigSymIndex>
  {
    std::size_t operator()(const ::muse2::SigSymIndex& s) const noexcept { return s.hash(); }
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace std
