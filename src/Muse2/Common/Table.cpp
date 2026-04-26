#include "Table.hpp"

#include <Muse2/Common/Exception.hpp>

#include <Muse2/Util/Misc.hpp>
#include <Muse2/Util/String.hpp>

#include <algorithm>
#include <charconv>
#include <sstream>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  namespace
  {
    //----------------------------------------------------------------------------------------------------------------//

    constexpr auto TABLESPEC_TABLE_SEPARATOR = ':';
    constexpr auto TABLESPEC_COLUMN_SEPARATOR = ',';

    //----------------------------------------------------------------------------------------------------------------//
  } // end namespace

  //------------------------------------------------------------------------------------------------------------------//

  std::size_t Table::getColumnSize(const Column& column)
  {
    return std::visit([](auto& v) { return v.size(); }, column);
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::string Table::toString(const ColumnNameOrIndex& columnNameOrIndex)
  {
    return std::visit(util::Overloaded{[](const std::string& name) {
                                         std::stringstream ss;
                                         ss << '\'' << name << '\'';
                                         return ss.str();
                                       },
                          [](std::size_t index) {
                            std::stringstream ss;
                            ss << index;
                            return ss.str();
                          }},
        columnNameOrIndex);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Table::vetNewColumn(const std::string& colName, const Column& column) const
  {
    if (std::find(m_columnNames.begin(), m_columnNames.end(), colName) != m_columnNames.end())
    {
      std::stringstream ss;
      ss << "Duplicate column name '" << colName << "'.";
      throw RuntimeException(ss.str());
    }

    if (!m_columns.empty() && getColumnSize(m_columns[0]) != getColumnSize(column))
    {
      std::stringstream ss;
      ss << "Column '" << colName << "' has " << getColumnSize(column) << " values (expected "
         << getColumnSize(m_columns[0]) << " values).";
      throw RuntimeException(ss.str());
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Table::addColumn(const std::string_view& colName, const Column& column)
  {
    std::string colNameStr(colName.data(), colName.size());
    vetNewColumn(colNameStr, column);
    m_columnNames.emplace_back(colNameStr);
    m_columns.emplace_back(column);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Table::addColumn(const std::string_view& colName, Column&& column)
  {
    std::string colNameStr(colName.data(), colName.size());
    vetNewColumn(colNameStr, column);
    m_columnNames.emplace_back(colNameStr);
    m_columns.emplace_back(std::move(column));
  }

  //------------------------------------------------------------------------------------------------------------------//

  Table& Table::operator+=(const Table& otherTable)
  {
    assert(this != &otherTable);

    if (empty())
      *this = otherTable;
    else
      appendTable(otherTable);

    return *this;
  }

  //------------------------------------------------------------------------------------------------------------------//

  Table& Table::operator+=(Table&& otherTable)
  {
    assert(this != &otherTable);

    if (empty())
      *this = std::move(otherTable);
    else
      appendTable(otherTable);

    return *this;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Table::checkTableCompatible(const Table& otherTable)
  {
    // Verify that tables are compatible (i.e., have the same number and types of columns)

    if (m_columnNames != otherTable.m_columnNames)
      throw ConfigException("Tables' headers do not match.");

    assert(m_columns.size() == otherTable.m_columns.size());

    auto colCount = m_columns.size();
    for (std::size_t col = 0; col < colCount; col++)
    {
      if (m_columns[col].index() != otherTable.m_columns[col].index())
      {
        std::stringstream ss;
        ss << "The types of column '" << m_columnNames[col] << "' do not match.";
        throw ConfigException(ss.str());
      }
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Table::appendTable(const Table& otherTable)
  {
    checkTableCompatible(otherTable);

    auto colCount = m_columns.size();
    for (std::size_t col = 0; col < colCount; col++)
    {
      std::visit(
          [](auto& thisVector, auto& otherVector) {
            if constexpr (std::is_same_v<std::decay_t<decltype(thisVector)>, std::decay_t<decltype(otherVector)>>)
              thisVector.insert(thisVector.end(), otherVector.begin(), otherVector.end()); // NOLINT
          },
          m_columns[col], otherTable.m_columns[col]);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  const Table::Column& Table::getColumn(const ColumnNameOrIndex& columnNameOrIndex) const
  {
    return std::visit(util::Overloaded{[this](const std::string& name) -> const Column& {
                                         auto itr = std::find(m_columnNames.begin(), m_columnNames.end(), name);
                                         if (itr != m_columnNames.end())
                                         {
                                           return m_columns[itr - m_columnNames.begin()];
                                         }
                                         else
                                         {
                                           THROW_CONFIG_EX("Column '" << name << "' is not in the table.");
                                         }
                                       },
                          [this](std::size_t index) -> const Column& {
                            if (index > 0 && index <= m_columns.size())
                            {
                              return m_columns[index - 1];
                            }
                            else
                            {
                              THROW_CONFIG_EX("Column " << index << " is not in the table.");
                            }
                          }},
        columnNameOrIndex);
  }

  //------------------------------------------------------------------------------------------------------------------//

  TableSpec parseTableSpec(const std::string_view& tableSpecStr)
  {
    constexpr int TEN_BASE = 10;

    TableSpec tableSpec;

    std::size_t pos = 0;
    pos = tableSpecStr.find(TABLESPEC_TABLE_SEPARATOR, pos);

    auto tableNameLen = (pos != std::string_view::npos) ? pos : tableSpecStr.size();

    if (tableNameLen == 0)
      throw ConfigException("Table name is missing.");

    tableSpec.tableName = std::string(tableSpecStr.data(), tableNameLen);

    if (tableSpec.tableName.find(TABLESPEC_COLUMN_SEPARATOR) != std::string::npos)
      throw ConfigException("Invalid table spec.");

    if (pos != std::string_view::npos)
      ++pos;

    std::size_t colIndex = 0;
    while (pos != std::string_view::npos)
    {
      auto colNamePos = pos;

      pos = tableSpecStr.find(TABLESPEC_COLUMN_SEPARATOR, pos);

      auto colNameLen = (pos != std::string_view::npos) ? (pos - colNamePos) : (tableSpecStr.size() - colNamePos);

      if (colNameLen == 0)
        throw ConfigException("Invalid table spec.");

      auto end = &tableSpecStr[colNamePos + colNameLen];
      std::size_t index;
      auto result = std::from_chars(&tableSpecStr[colNamePos], end, index, TEN_BASE);

      if (result.ptr == end && result.ec == std::errc{})
      {
        if (index == 0)
          throw ConfigException("Invalid column index 0 specified.");

        tableSpec.columnIds.emplace_back(index);
      }
      else
      {
        tableSpec.columnIds.emplace_back(std::string(&tableSpecStr[colNamePos], colNameLen));
      }

      ++colIndex;

      if (pos != std::string_view::npos)
        ++pos;
    }

    return tableSpec;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const TableSpec& tableSpec)
  {
    os << tableSpec.tableName;

    if (!tableSpec.columnIds.empty())
      os << TABLESPEC_TABLE_SEPARATOR;

    for (auto& columnNameOrIndex : tableSpec.columnIds)
    {
      if (&columnNameOrIndex != &tableSpec.columnIds.front())
        os << TABLESPEC_COLUMN_SEPARATOR;

      std::visit([&](auto& c) { os << c; }, columnNameOrIndex);
    }

    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::istream& operator>>(std::istream& is, TableSpec& tableSpec)
  {
    constexpr std::size_t N = 1024;

    char buf[N];

    is.getline(buf, N);

    if (is)
    {
      try
      {
        tableSpec = parseTableSpec(buf);
      }
      catch (const std::exception&)
      {
        is.setstate(std::ios_base::failbit);
      }
    }

    return is;
  }
}

  //------------------------------------------------------------------------------------------------------------------//
