
#include "KdbTraits.hpp"

#include <Muse2/Common/Exception.hpp>
#include <Muse2/Util/Misc.hpp>
#include <Muse2/Util/String.hpp>
#include <iostream>
#include <k.h>

namespace muse2::kdbtraits
{

  using namespace muse2::util;

  constexpr std::string_view SIGNAL_NAME_FIELD_ID = "SIGNAME";
  constexpr std::size_t SCHEMA_PROPERTY_LOCAL_TIME = 1;

  void initKdbMemoryManager()
  {
    char p[] = "";
    khp(p, -1);
  }

  // See: https://code.kx.com/q/interfaces/c-client-for-q/#strings-and-datetimes
  NanoTimestamp unix2KdbTimestamp(NanoTimestamp ts)
  {
    //  q time types have an epoch of 2000.01.01D00:00:00
    return ts - std::chrono::days(10'957);
  }

  //-------------------------------------------- SchemaBuilder -------------------------------------------------------//

  SchemaBuilder::SchemaBuilder(LayoutList& layout, const RequestedSchema& schema) : m_layout(layout)
  {
    using PosType [[maybe_unused]] = std::tuple_element_t<2, LayoutList::value_type>;
    assert(schema.size() < static_cast<std::size_t>(std::numeric_limits<PosType>::max()));
    // Compile schema
    int16_t pos = 0;
    for (const auto& fld : schema)
    {
      auto upFld = toUpperCopy(fld);
      if (!m_compSchema.insert({std::move(upFld), pos++}).second)
        THROW_CONFIG_EX("Schema field '" << fld << "' is provided more than once.");
    }
  }

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define ADD_FIELD_OPTS(fieldType, opts)                                                                                \
  do                                                                                                                   \
  {  \
    std::string upId = toUpperCopy(id);                                                                                \
    const auto pos = getSchemaPos(upId);                                                                               \
    assert(m_usedId.insert(upId).second);                                                                              \
    m_layout.emplace_back(std::move(upId), (fieldType), pos, (opts));                                                  \
  } while (false)

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define ADD_FIELD(fieldType) ADD_FIELD_OPTS(fieldType, 0)

  SchemaBuilder& SchemaBuilder::addBoolean(std::string_view id)
  {
    ADD_FIELD(KB);
    return *this;
  }

  SchemaBuilder& SchemaBuilder::addGuid(std::string_view id)
  {
    ADD_FIELD(UU);
    return *this;
  }

  SchemaBuilder& SchemaBuilder::addByte(std::string_view id)
  {
    ADD_FIELD(KG);
    return *this;
  }

  SchemaBuilder& SchemaBuilder::addShort(std::string_view id)
  {
    ADD_FIELD(KH);
    return *this;
  }

  SchemaBuilder& SchemaBuilder::addInt(std::string_view id)
  {
    ADD_FIELD(KI);
    return *this;
  }

  SchemaBuilder& SchemaBuilder::addLong(std::string_view id)
  {
    ADD_FIELD(KJ);
    return *this;
  }

  SchemaBuilder& SchemaBuilder::addReal(std::string_view id)
  {
    ADD_FIELD(KE);
    return *this;
  }

  SchemaBuilder& SchemaBuilder::addFloat(std::string_view id)
  {
    ADD_FIELD(KF);
    return *this;
  }

  SchemaBuilder& SchemaBuilder::addChar(std::string_view id)
  {
    ADD_FIELD(KC);
    return *this;
  }

  SchemaBuilder& SchemaBuilder::addSymbol(std::string_view id)
  {
    ADD_FIELD(KS);
    return *this;
  }

  SchemaBuilder& SchemaBuilder::addTimestamp(std::string_view id, bool useLocalTime)
  {
    ADD_FIELD_OPTS(KP, useLocalTime ? SCHEMA_PROPERTY_LOCAL_TIME : 0);
    return *this;
  }

  SchemaBuilder& SchemaBuilder::addMonth(std::string_view id)
  {
    ADD_FIELD(KM);
    return *this;
  }

  SchemaBuilder& SchemaBuilder::addDate(std::string_view id)
  {
    ADD_FIELD(KD);
    return *this;
  }

  SchemaBuilder& SchemaBuilder::addTimespan(std::string_view id, bool useLocalTime)
  {
    ADD_FIELD_OPTS(KN, useLocalTime ? SCHEMA_PROPERTY_LOCAL_TIME : 0);
    return *this;
  }

  SchemaBuilder& SchemaBuilder::addMinute(std::string_view id)
  {
    ADD_FIELD(KU);
    return *this;
  }

  SchemaBuilder& SchemaBuilder::addSecond(std::string_view id)
  {
    ADD_FIELD(KV);
    return *this;
  }

  SchemaBuilder& SchemaBuilder::addTime(std::string_view id)
  {
    ADD_FIELD(KT);
    return *this;
  }

  SchemaBuilder& SchemaBuilder::addTable(std::string_view id)
  {
    ADD_FIELD(XT);
    return *this;
  }

  SchemaBuilder& SchemaBuilder::addDict(std::string_view id)
  {
    ADD_FIELD(XD);
    return *this;
  }

  int16_t SchemaBuilder::getSchemaPos(const std::string& upId) const
  {
    if (m_compSchema.empty())
      return m_layout.size();

    int16_t ret = -1;
    auto it = m_compSchema.find(upId);
    if (it != m_compSchema.end())
      ret = it->second;
    return ret;
  }

  //---------------------------------------- SchemaBuilderManager ----------------------------------------------------//

  SchemaBuilderManager::SchemaBuilderManager(LayoutList& layout, const RequestedSchema& schema)
    : SchemaBuilder(layout, schema)
  {}

  void SchemaBuilderManager::checkSchemaCorrectness(const SigType& sigType) const
  {
    for (const auto& es : m_compSchema)
    {
      bool found = false;
      for (const auto& el : m_layout)
      {
        if (std::get<std::string>(el) == es.first)
        {
          found = true;
          break;
        }
      }
      if (!found)
      {
        THROW_CONFIG_EX("Requested schema field '"
            << es.first << "' is not defined for signal type '" << sigType << "'. Defined fields are: "
            << util::inLine(m_layout, ", ", [](auto& out, auto& val) { out << std::get<std::string>(val); }));
      }
    }
  }

  bool SchemaBuilderManager::requestedSignalName() const
  {
    return m_compSchema.find(std::string(SIGNAL_NAME_FIELD_ID)) != m_compSchema.end();
  }

  //----------------------------------------------- Buffer -----------------------------------------------------------//

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define CHECK_PRECONDITIONS(expectedType)                                                                              \
  do                                                                                                                   \
  {                                                                                                                    \
    assert(m_layoutCurPos < m_layout.size());                                                                          \
    assert(m_curSize < m_batchSize);                                                                                   \
    assert(std::get<1>(m_layout[m_layoutCurPos]) == (expectedType));                                                   \
  } while (false)

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define ADD_NEXT_VALUE_TRANSFORMED(accessor, value, valueTransformer)                                                  \
  do                                                                                                                   \
  {                                                                                                                    \
    auto pos = std::get<2>(m_layout[m_layoutCurPos]);                                                                  \
    if (pos >= 0)                                                                                                      \
    {                                                                                                                  \
      auto pK0 = static_cast<K>(m_dataBuf);                                                                            \
      /* NOLINTNEXTLINE(cppcoreguidelines-pro-type-union-access,cppcoreguidelines-pro-type-cstyle-cast) */             \
      accessor(kK(pK0)[pos])[m_curSize] = valueTransformer(value, m_layoutCurPos);                                     \
    }                                                                                                                  \
    ++m_layoutCurPos;                                                                                                  \
  } while (false)

  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define NOOP_TRANSFORMER(val, pos) (val)

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define ADD_NEXT_VALUE(accessor, value) ADD_NEXT_VALUE_TRANSFORMED(accessor, value, NOOP_TRANSFORMER)

  Buffer::Buffer(SchemaBuilder::LayoutList layout, uint32_t batchSize, NanoDuration localTimeShift)
    : m_layout(std::move(layout)), m_batchSize(batchSize), m_localTimeShift(localTimeShift)
  {
    assert(!m_layout.empty());
    if (!batchSize)
      THROW_CONFIG_EX("Kdb buffer batch size cannot be 0");

    auto num = std::count_if(m_layout.begin(), m_layout.end(), [](const auto& e) { return std::get<2>(e) >= 0; });
    auto pK0 = ktn(0, num);
    for (const auto& e : m_layout)
    {
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-union-access,cppcoreguidelines-pro-type-cstyle-cast)
      auto pos = std::get<2>(e);
      if (pos < 0)
        continue;
      // XD (dict) and XT (table) are scalar K objects, so a "vector of dict/table" must be stored
      // as a general list column. Each row element is a K handle.
      const auto kType = std::get<1>(e);
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-union-access,cppcoreguidelines-pro-type-cstyle-cast)
      kK(pK0)[pos] = (kType == XD || kType == XT) ? ktn(0, m_batchSize) : ktn(kType, m_batchSize);
    }
    m_dataBuf = pK0;
    m_layoutCurPos = 0;
    m_curSize = 0;
  }

  Buffer::Buffer(Buffer&& from) noexcept : m_layout(std::move(from.m_layout)), m_localTimeShift(from.m_localTimeShift)
  {
    m_batchSize = from.m_batchSize;

    m_layoutCurPos = from.m_layoutCurPos;
    from.m_layoutCurPos = 0;
    m_curSize = from.m_curSize;
    from.m_curSize = 0;
    m_dataBuf = from.m_dataBuf;
    from.m_dataBuf = nullptr;
  }

  Buffer& Buffer::operator=(Buffer&& from) noexcept
  {
    m_layout = std::move(from.m_layout);
    m_batchSize = from.m_batchSize;

    m_layoutCurPos = from.m_layoutCurPos;
    from.m_layoutCurPos = 0;
    m_curSize = from.m_curSize;
    from.m_curSize = 0;
    m_dataBuf = from.m_dataBuf;
    from.m_dataBuf = nullptr;
    m_localTimeShift = from.m_localTimeShift;
    return *this;
  }

  Buffer::~Buffer()
  {
    if (m_dataBuf)
      r0(static_cast<K>(m_dataBuf));
  }

  Buffer& Buffer::addBoolean(bool value)
  {
    CHECK_PRECONDITIONS(KB);
    ADD_NEXT_VALUE(kG, value);
    return *this;
  }

  Buffer& Buffer::addGuid(const unsigned char value[16])
  {
    CHECK_PRECONDITIONS(UU);

    auto pos = std::get<2>(m_layout[m_layoutCurPos]);
    if (pos >= 0)
    {
      auto pK = static_cast<K>(m_dataBuf);
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-union-access,cppcoreguidelines-pro-type-cstyle-cast)
      memcpy(kU(kK(pK)[pos])[m_curSize].g, value, sizeof(U::g) / sizeof(G));
    }
    ++m_layoutCurPos;
    return *this;
  }

  Buffer& Buffer::addByte(char value)
  {
    CHECK_PRECONDITIONS(KG);
    ADD_NEXT_VALUE(kG, value);
    return *this;
  }

  Buffer& Buffer::addShort(int16_t value)
  {
    // NOLINTNEXTLINE(google-runtime-int)
    static_assert(std::is_same_v<int16_t, short>);
    CHECK_PRECONDITIONS(KH);
    ADD_NEXT_VALUE(kH, value);
    return *this;
  }

  Buffer& Buffer::addInt(int value)
  {
    CHECK_PRECONDITIONS(KI);
    ADD_NEXT_VALUE(kI, value);
    return *this;
  }

  Buffer& Buffer::addLong(int64_t value)
  {
    // NOLINTNEXTLINE(google-runtime-int)
    static_assert(std::is_same_v<int64_t, long>);
    CHECK_PRECONDITIONS(KJ);
    ADD_NEXT_VALUE(kJ, value);
    return *this;
  }

  Buffer& Buffer::addReal(float value)
  {
    CHECK_PRECONDITIONS(KE);
    ADD_NEXT_VALUE(kE, value);
    return *this;
  }

  Buffer& Buffer::addFloat(double value)
  {
    CHECK_PRECONDITIONS(KF);
    ADD_NEXT_VALUE(kF, value);
    return *this;
  }

  Buffer& Buffer::addChar(char value)
  {
    CHECK_PRECONDITIONS(KC);
    ADD_NEXT_VALUE(kC, value);
    return *this;
  }

  Buffer& Buffer::addSymbol(const char* value)
  {
    CHECK_PRECONDITIONS(KS);
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
    ADD_NEXT_VALUE(kS, ss(const_cast<char*>(value)));
    return *this;
  }

  Buffer& Buffer::addSymbol(const char* value, std::size_t n)
  {
    CHECK_PRECONDITIONS(KS);
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
    ADD_NEXT_VALUE(kS, sn(const_cast<char*>(value), n));
    return *this;
  }

  Buffer& Buffer::addTimestamp(int64_t value)
  {
    CHECK_PRECONDITIONS(KP);
    ADD_NEXT_VALUE_TRANSFORMED(kJ, value, shiftLocalTime);
    return *this;
  }

  Buffer& Buffer::addTimestamp(NanoTimestamp value)
  {
    CHECK_PRECONDITIONS(KP);
    ADD_NEXT_VALUE_TRANSFORMED(kJ, value, shiftLocalTime);
    return *this;
  }

  Buffer& Buffer::addMonth(int value)
  {
    CHECK_PRECONDITIONS(KM);
    ADD_NEXT_VALUE(kI, value);
    return *this;
  }

  Buffer& Buffer::addDate(int value)
  {
    CHECK_PRECONDITIONS(KD);
    ADD_NEXT_VALUE(kI, value);
    return *this;
  }

  Buffer& Buffer::addTimespan(int64_t value)
  {
    CHECK_PRECONDITIONS(KN);
    ADD_NEXT_VALUE_TRANSFORMED(kJ, value, shiftLocalTime);
    return *this;
  }

  Buffer& Buffer::addTimespan(NanoDuration value)
  {
    CHECK_PRECONDITIONS(KN);
    ADD_NEXT_VALUE_TRANSFORMED(kJ, value, shiftLocalTime);
    return *this;
  }

  Buffer& Buffer::addMinute(int value)
  {
    CHECK_PRECONDITIONS(KU);
    ADD_NEXT_VALUE(kI, value);
    return *this;
  }

  Buffer& Buffer::addSecond(int value)
  {
    CHECK_PRECONDITIONS(KV);
    ADD_NEXT_VALUE(kI, value);
    return *this;
  }

  Buffer& Buffer::addTime(int value)
  {
    CHECK_PRECONDITIONS(KT);
    ADD_NEXT_VALUE(kI, value);
    return *this;
  }

  Buffer& Buffer::addTable(KHandle table)
  {
    CHECK_PRECONDITIONS(XT);

    auto pos = std::get<2>(m_layout[m_layoutCurPos]);
    if (pos >= 0)
    {
      auto pK = static_cast<K>(m_dataBuf);
      K& tableK = kK(kK(pK)[pos])[m_curSize];
      if (tableK)
        r0(tableK);
      tableK = static_cast<K>(table);
    }
    ++m_layoutCurPos;
    return *this;
  }

  Buffer& Buffer::addDict(KHandle keys, KHandle values)
  {
    CHECK_PRECONDITIONS(XD);

    auto pos = std::get<2>(m_layout[m_layoutCurPos]);
    if (pos >= 0)
    {
      auto pK = static_cast<K>(m_dataBuf);
      K dict = xD(static_cast<K>(keys), static_cast<K>(values));
      K& dictK = kK(kK(pK)[pos])[m_curSize];
      if (dictK)
        r0(dictK);
      dictK = dict;
    }
    ++m_layoutCurPos;
    return *this;
  }

  int64_t Buffer::shiftLocalTime(NanoTimestamp value, int16_t pos)
  {
    assert(pos >= 0 && static_cast<size_t>(pos) < m_layout.size());
    auto opts = std::get<3>(m_layout[pos]);
    if (opts & SCHEMA_PROPERTY_LOCAL_TIME)
      value += m_localTimeShift;
    return unix2KdbTimestamp(value).time_since_epoch().count();
  }

  int64_t Buffer::shiftLocalTime(NanoDuration value, int16_t pos)
  {
    assert(pos >= 0 && static_cast<size_t>(pos) < m_layout.size());
    auto opts = std::get<3>(m_layout[pos]);
    if (opts & SCHEMA_PROPERTY_LOCAL_TIME)
      value += m_localTimeShift ;
    return (value.count() + NANOS_IN_DAY)%NANOS_IN_DAY;
  }

  int64_t Buffer::shiftLocalTime(int64_t value, int16_t pos)
  {
    assert(pos >= 0 && static_cast<size_t>(pos) < m_layout.size());
    auto opts = std::get<3>(m_layout[pos]);
    if (opts & SCHEMA_PROPERTY_LOCAL_TIME)
      value += m_localTimeShift.count();
    return value;
  }

  // ------------------------------------------ KdbBufferManager -----------------------------------------------------//

  KdbBufferManager::KdbBufferManager(SchemaBuilder::LayoutList layout, uint32_t batchSize, NanoDuration localTimeShift)
    : Buffer(std::move(layout), batchSize, localTimeShift)
  {}

  void KdbBufferManager::reset()
  {
    m_layoutCurPos = 0;
    m_curSize = 0;
  }

  void KdbBufferManager::shrink()
  {
    auto pK = static_cast<K>(m_dataBuf);
    for (J i = 0; i < pK->n; ++i) // NOLINT(cppcoreguidelines-pro-type-union-access)
      kK(pK)[i]->n = m_curSize;   // NOLINT
  }

  void KdbBufferManager::endRow()
  {
    assert(m_layoutCurPos == m_layout.size());
    m_layoutCurPos = 0;
    ++m_curSize;
  }

} // namespace muse2::kdbtraits

