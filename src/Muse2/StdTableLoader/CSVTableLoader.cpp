#include <Muse2/Common/Engine.hpp>
#include <Muse2/Common/Registry.hpp>
#include <Muse2/Common/XMLConfig.hpp>

#include <Muse2/Util/Misc.hpp>

#include <charconv>
#include <cmath>
#include <fstream>

namespace
{
  //------------------------------------------------------------------------------------------------------------------//

  using namespace muse2;

  enum ColumnType : std::size_t
  {
    COL_TYPE_INT,
    COL_TYPE_DOUBLE,
    COL_TYPE_CHAR,
    COL_TYPE_STRING,
    COL_TYPE_BOOL,
    COL_TYPE_END
  };

  const std::vector<std::string> COLUMN_TYPE_NAMES = {"int", "double", "char", "string", "bool"};

  //------------------------------------------------------------------------------------------------------------------//

  struct ColumnSpec
  {
    std::string name;
    Table::Column column;
  };

  //------------------------------------------------------------------------------------------------------------------//

  class ColumnError : public Exception
  {
  public:
    ColumnError(const std::string_view& err, std::size_t column) noexcept : Exception(err), m_column(column) {}
    std::size_t getColumn() const { return m_column; }

  private:
    std::size_t m_column;
  };

  //------------------------------------------------------------------------------------------------------------------//

  ColumnType toColumnType(const std::string_view& columnTypeName)
  {
    auto itr = std::find(
        COLUMN_TYPE_NAMES.begin(), COLUMN_TYPE_NAMES.end(), std::string(columnTypeName.data(), columnTypeName.size()));

    if (itr != COLUMN_TYPE_NAMES.end())
      return ColumnType(itr - COLUMN_TYPE_NAMES.begin());
    else
    {
      std::stringstream ss;
      ss << "Unknown column type '" << columnTypeName << "'.";
      throw ConfigException(ss.str());
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::vector<ColumnSpec> parseColumnSpecs(const tinyxml2::XMLElement& config)
  {
    constexpr auto ATTR_COLUMNS = "Columns";
    constexpr auto COLUMN_SPEC_NAME_TYPE_SEPARATOR = ':';
    constexpr auto COLUMN_SPEC_LIST_SEPARATOR = ',';

    std::string columnSpecsStr;
    XMLConfig::parseAttribute(config, ATTR_COLUMNS, columnSpecsStr);

    std::vector<ColumnSpec> columnSpecs;

    try
    {
      util::parseKeyValuePairs(columnSpecsStr, COLUMN_SPEC_NAME_TYPE_SEPARATOR, COLUMN_SPEC_LIST_SEPARATOR,
          [&](const auto& name, const auto& type) {
            if (!name.empty())
            {
              ColumnType columnType;

              try
              {
                columnType = toColumnType(type);
              }
              catch (const std::exception& ex)
              {
                THROW_CONFIG_EX_XML("Unsupported type '" << type << "' specified for column '" << name << "'.", config);
              }

              Table::Column column;

              switch (columnType)
              {
                case COL_TYPE_INT: column = std::vector<int64_t>{}; break;
                case COL_TYPE_DOUBLE: column = std::vector<double>{}; break;
                case COL_TYPE_CHAR: column = std::vector<char>{}; break;
                case COL_TYPE_STRING: column = std::vector<std::string>{}; break;
                case COL_TYPE_BOOL: column = std::vector<bool>{}; break;
                default:
                  THROW_CONFIG_EX_XML(
                      "Unexpected type '" << type << "' specified for column '" << name << "'.", config);
              }

              columnSpecs.push_back({std::string(name.data(), name.size()), std::move(column)});
            }
            else
            {
              columnSpecs.push_back({});
            }
          });
    }
    catch (const ConfigException&)
    {
      throw;
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX_XML(ex, "Error parsing column specifications.", config);
    }

    return columnSpecs;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void parseField(const std::string_view& token, Table::Column& tableColumn)
  {
    std::visit(util::Overloaded{[&](std::vector<int64_t>& column) {
                                  auto endPtr = token.data() + token.size();
                                  int64_t val;
                                  auto result = std::from_chars(token.data(), endPtr, val);

                                  if (result.ptr != endPtr || result.ec != std::errc{})
                                    throw RuntimeException("Invalid integer value.");

                                  column.push_back(val);
                                },
                   [&](std::vector<double>& column) {
                     // std::from_chars<double> is not implemented as of devtoolset-9
                     char buf[token.size() + 1];
                     std::memcpy(buf, token.data(), token.size());
                     buf[token.size()] = '\0';

                     char* endPtr;
                     auto val = std::strtod(buf, &endPtr);

                     if (val == HUGE_VAL || *endPtr != '\0')
                       throw RuntimeException("Invalid double value.");

                     column.push_back(val);
                   },
                   [&](std::vector<char>& column) {
                     if (token.size() != 1)
                       throw RuntimeException("Invalid char value.");

                     column.push_back(token[0]);
                   },
                   [&](std::vector<std::string>& column) { column.emplace_back(token.data(), token.size()); },
                   [&](std::vector<bool>& column) { column.push_back(util::parseBool(token)); }},
        tableColumn);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void parseCsvLine(const std::string_view& line, std::vector<ColumnSpec>& columnSpecs)
  {
    constexpr auto CSV_SEPARATOR = ',';

    std::size_t col = 0;

    try
    {
      util::tokenize(line, CSV_SEPARATOR, [&](const auto& token) {
        // See if we need to skip the column
        if (!columnSpecs[col].name.empty())
          parseField(token, columnSpecs[col].column);

        col++;

        return col < columnSpecs.size();
      });
    }
    catch (const std::exception& ex)
    {
      throw ColumnError(ex.what(), col);
    }

    if (col != columnSpecs.size())
      throw ConfigException("Too few columns.");
  }

  //------------------------------------------------------------------------------------------------------------------//

  void readCsv(
      const std::filesystem::path& filePath, std::vector<ColumnSpec>& columnSpecs, const tinyxml2::XMLElement& config)
  {
    uint32_t lineNo = 0;

    // Open file
    std::ifstream fileStream(filePath, std::ios::in | std::ios::binary);
    if (!fileStream)
    {
      THROW_CONFIG_EX_XML("Could not open file '" << filePath.string() << "' for reading.", config);
    }

    try
    {
      constexpr std::size_t BUF_SIZE = 262144;
      char buf[BUF_SIZE];

      while (!fileStream.eof())
      {
        // Read the next line
        lineNo++;

        fileStream.getline(buf, BUF_SIZE, '\n');
        if (fileStream.bad())
          throw ConfigException("File read error.");

        auto bufLen = std::strlen(buf);

        if (bufLen > 0 && buf[bufLen - 1] == '\r')
          bufLen--;

        // Exclude comments
        if (bufLen > 0 && buf[0] != '#')
          parseCsvLine({buf, bufLen}, columnSpecs);
      }
    }
    catch (const ColumnError& ex)
    {
      THROW_CONFIG_EX_XML("Error in " << filePath.string() << " (line " << lineNo << ", column '"
                                      << columnSpecs[ex.getColumn()].name << "'): " << ex.what(),
          config);
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX_XML(ex, "Error reading " << filePath.string() << " (line " << lineNo << ")", config);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void parseInlineData(const tinyxml2::XMLElement& config, std::vector<ColumnSpec>& columnSpecs)
  {
    constexpr auto ELEM_ROW = "Row";

    for (auto rowElemPtr = config.FirstChildElement(ELEM_ROW); rowElemPtr;
         rowElemPtr = rowElemPtr->NextSiblingElement(ELEM_ROW))
    {
      XMLConfig::markProcessed(rowElemPtr);
      auto text = rowElemPtr->GetText();
      parseCsvLine(text, columnSpecs);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  Table loadTable(Engine& engine, const tinyxml2::XMLElement& config)
  {
    constexpr auto ATTR_FILE = "File";

    auto columnSpecs = parseColumnSpecs(config);

    std::filesystem::path filePath;    auto hasFileConfig
        = XMLConfig::parseFormatAttribute(config, ATTR_FILE, filePath, std::filesystem::path(), engine.getFormatMap());

    if (hasFileConfig)
      readCsv(filePath, columnSpecs, config);

    parseInlineData(config, columnSpecs);

    Table table;

    for (auto& columnSpec : columnSpecs)
    {
      if (!columnSpec.name.empty())
        table.addColumn(columnSpec.name, columnSpec.column);
    }

    return table;
  }

  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_TABLE_LOADER("", "CSV", loadTable);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace