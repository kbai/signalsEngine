#pragma once

#include "Signal.hpp"

#include <cstdint>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// Header file "k.h" (and its types) shouldn't be exposed in any class header, because it leads to name collision in
// third-party libraries when included in the most of our headers. "k.h" uses one symbol types (like K, U, G, P) that
// collides with template parameters in the boost library (at least)

namespace muse2::kdbtraits
{

  void initKdbMemoryManager();
  NanoTimestamp unix2KdbTimestamp(NanoTimestamp ts);

  using KHandle = void*;

  class SchemaBuilderManager;

  class SchemaBuilder
  {
    friend class SchemaBuilderManager;

  public:
    using LayoutList = std::vector<std::tuple<std::string, int16_t, int16_t, std::size_t>>;
    using RequestedSchema = std::vector<std::string>;

    // TODO Andy: Extend implementation
    //SchemaBuilder& startMixedList();
    //SchemaBuilder& endMixedList();

    SchemaBuilder& addBoolean(std::string_view id);
    SchemaBuilder& addGuid(std::string_view id);
    SchemaBuilder& addByte(std::string_view id);
    SchemaBuilder& addShort(std::string_view id);
    SchemaBuilder& addInt(std::string_view id);
    SchemaBuilder& addLong(std::string_view id);
    SchemaBuilder& addReal(std::string_view id);
    SchemaBuilder& addFloat(std::string_view id);
    SchemaBuilder& addChar(std::string_view id);
    SchemaBuilder& addSymbol(std::string_view id);
    SchemaBuilder& addTimestamp(std::string_view id, bool useLocalTime);
    SchemaBuilder& addMonth(std::string_view id);
    SchemaBuilder& addDate(std::string_view id);
    SchemaBuilder& addTimespan(std::string_view id, bool useLocalTime);
    SchemaBuilder& addMinute(std::string_view id);
    SchemaBuilder& addSecond(std::string_view id);
    SchemaBuilder& addTime(std::string_view id);
    SchemaBuilder& addTable(std::string_view id);
    SchemaBuilder& addDict(std::string_view id);

  private:
    SchemaBuilder(LayoutList& layout, const RequestedSchema& schema);
    int16_t getSchemaPos(const std::string& upId) const;

    LayoutList& m_layout;
    std::unordered_map<std::string, int16_t> m_compSchema;
    std::unordered_set<std::string> m_usedId;
  };

  class SchemaBuilderManager : public SchemaBuilder
  {
  public:
    SchemaBuilderManager(LayoutList& layout, const RequestedSchema& schema);
    void checkSchemaCorrectness(const SigType& sigType) const;
    bool requestedSignalName() const;
  };

  class KdbBufferManager;

  class Buffer
  {
    friend class KdbBufferManager;

  public:
    Buffer(const Buffer& from) = delete;
    Buffer& operator=(const Buffer& from) = delete;

    Buffer& addBoolean(bool value);
    Buffer& addGuid(const unsigned char value[16]);
    Buffer& addByte(char value);
    Buffer& addShort(int16_t value);
    Buffer& addInt(int value);
    Buffer& addLong(int64_t value);
    Buffer& addReal(float value);
    Buffer& addFloat(double value);
    Buffer& addChar(char value);
    Buffer& addSymbol(const char* value);
    Buffer& addSymbol(const char* value, std::size_t n);
    Buffer& addTimestamp(int64_t value);
    Buffer& addTimestamp(NanoTimestamp value);
    Buffer& addMonth(int value);
    Buffer& addDate(int value);
    Buffer& addTimespan(int64_t value);
    Buffer& addTimespan(NanoDuration value);
    Buffer& addMinute(int value);
    Buffer& addSecond(int value);
    Buffer& addTime(int value);
    Buffer& addTable(KHandle table);
    Buffer& addDict(KHandle keys, KHandle values);

    template <typename T>
    Buffer& addSymbol(const StringID<T>& value)
    {
      addSymbol(value.str);
      return *this;
    }

  private:
    Buffer() = default;
    Buffer(SchemaBuilder::LayoutList layout, uint32_t batchSize, NanoDuration localTimeShift);
    Buffer(Buffer&& from) noexcept;
    Buffer& operator=(Buffer&& from) noexcept;
    ~Buffer();

    int64_t shiftLocalTime(NanoTimestamp value, int16_t pos);
    int64_t shiftLocalTime(NanoDuration value, int16_t pos);
    int64_t shiftLocalTime(int64_t value, int16_t pos);

    SchemaBuilder::LayoutList m_layout;
    uint32_t m_batchSize = 5;

    uint32_t m_layoutCurPos = 0;
    uint32_t m_curSize = 0;
    KHandle m_dataBuf = nullptr;
    NanoDuration m_localTimeShift;
  };

  class KdbBufferManager : public Buffer
  {
  public:
    KdbBufferManager() = default;
    KdbBufferManager(SchemaBuilder::LayoutList layout, uint32_t batchSize, NanoDuration localTimeShift);

    bool isEmptyBatch() const { return !m_curSize; }
    bool isFullBatch() const { return m_curSize == m_batchSize; }
    void init();
    void reset();
    void shrink();
    void endRow();
    KHandle getRawBuffer() const { return m_dataBuf; }

    uint32_t getLayoutPos() const { return m_layoutCurPos; }
    uint32_t getCurrentRow() const { return m_curSize; }
  };
} // namespace muse2::kdbtraits