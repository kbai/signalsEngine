#pragma once

#include "SymbolFilter.hpp"
#include "SymbolTable.hpp"
#include "SymbolTypes.hpp"

#include <boost/lexical_cast.hpp>
#include <boost/mp11.hpp>

#include <cassert>
#include <cstdint>
#include <functional>
#include <numeric>
#include <set>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  struct TableSpec;

  //-------------------------------------------------------------------------//

  struct TableSpec;

  //------------------------------------------------------------------------------------------------------------------//

  class Table
  {
  private:
    template <typename T>
    using Vectorize = std::vector<T>;

  public:
    template <typename... Ts>
    using Typelist = boost::mp11::mp_list<Ts...>;
    using ColumnTypes = boost::mp11::mp_list<int64_t, double, char, std::string, bool>;
    using Value = boost::mp11::mp_rename<ColumnTypes, std::variant>;
    using Column = boost::mp11::mp_transform<Vectorize, Value>;
    using ColumnNameOrIndex = std::variant<std::string, std::size_t>;

    void addColumn(const std::string_view& colName, const Column& column);
    void addColumn(const std::string_view& colName, Column&& column);

    Table& operator+=(const Table& otherTable);
    Table& operator+=(Table&& otherTable);

    bool empty() const { return m_columnNames.empty(); }

    std::size_t getColumnCount() const { return m_columnNames.size(); }
    std::size_t getRowCount() const { return m_columns.empty() ? 0 : getColumnSize(m_columns[0]); }

    const std::vector<std::string>& getColumnNames() const { return m_columnNames; }

    template <typename TFunction>
    void iterate(const TFunction& func) const;

    template <typename TTypeList, typename TFunction>
    void iterate(const std::vector<ColumnNameOrIndex>& requestedColumnIds, const TFunction& func) const;

    template <typename TTypeList, typename TFunction>
    void iterate(const TableSpec& tableSpec, const TFunction& func) const;

    template <size_t EXPECTED_COLUMN_COUNT, typename TFunction>
    void iterate(const std::vector<ColumnNameOrIndex>& requestedColumnIds, const TFunction& func) const;

    template <size_t EXPECTED_COLUMN_COUNT, typename TFunction>
    void iterate(const TableSpec& tableSpec, const TFunction& func) const;

  protected:
    static std::size_t getColumnSize(const Column& column);
    static std::string toString(const ColumnNameOrIndex& columnNameOrIndex);
    template <std::size_t COLUMN_COUNT, typename TRow, typename TColumns>
    static void fillTuple(TRow& row, const TColumns& columns, std::size_t rowIndex);

    std::vector<std::string> m_columnNames;
    std::vector<Column> m_columns;

    void vetNewColumn(const std::string& colName, const Column& column) const;
    void checkTableCompatible(const Table& otherTable);
    void appendTable(const Table& otherTable);

    template <std::size_t COLUMN_COUNT, typename TColumns>
    void selectColumns(TColumns& columns, const std::vector<ColumnNameOrIndex>& columnIds) const;

    const Table::Column& getColumn(const ColumnNameOrIndex& columnNameOrIndex) const;
    const Table::Column& getColumn(std::size_t index) const { return m_columns[index]; }

    template <typename TKeyTraits>
    friend class IndexedTable;
  };

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TKeyTraits>
  class IndexedTable : public Table
  {
  public:
    using IndexType = typename TKeyTraits::IndexType;
    using StringType = typename TKeyTraits::StringType;

    template <typename T>
    class ColumnHandle
    {
    public:
      ColumnHandle() = default;
      T operator[](IndexType index) const
      {
        assert(m_columnPtr);
        return (*m_columnPtr)[index];
      }

      operator bool() const { return m_columnPtr != nullptr; } // NOLINT(google-explicit-constructor)

    private:
      explicit ColumnHandle(const std::vector<T>& column) : m_columnPtr(&column) {}
      const std::vector<T>* m_columnPtr = nullptr;

      friend class IndexedTable<TKeyTraits>;
    };

    IndexedTable(const Table& sourceTable, SymbolTable& symbolTable, bool addMissingSymbols = true,
        const std::vector<Value>& defaults = {}, const std::string_view& indexColumnName = std::string_view(),
        const SymConverter& symConverter = PassThroughSymConverter(), const SymbolFilter& symFilter = SymbolFilter())
    {
      createFromTable(sourceTable, symbolTable, addMissingSymbols, defaults, indexColumnName, symConverter, symFilter);
    }

    template <typename T>
    ColumnHandle<T> getColumnHandle(ColumnNameOrIndex columnNameOrIndex) const;

    template <typename T>
    ColumnHandle<T> getColumnHandle(const TableSpec& tableSpec) const;

  private:
    template <typename T>
    static Column createIndexedColumn(const std::vector<int32_t>& indexVector, const std::vector<T>& srcDataColumn,
        SymbolTable& symbolTable, const T& defaultValue);

    template <typename T>
    static std::vector<int32_t> createIndexVector(const std::vector<T>& keyColumn, SymbolTable& symbolTable,
        const SymConverter& symConverter, const SymbolFilter& symFilter, bool addMissingSymbols);

    void createFromTable(const Table& sourceTable, SymbolTable& symbolTable, bool addMissingSymbols,
        const std::vector<Value>& defaults, const std::string_view& indexColumnName, const SymConverter& symConverter,
        const SymbolFilter& symFilter);
  };

  //------------------------------------------------------------------------------------------------------------------//

  struct TableSpec
  {
    std::string tableName;
    std::vector<Table::ColumnNameOrIndex> columnIds;
  };

  //------------------------------------------------------------------------------------------------------------------//

  TableSpec parseTableSpec(const std::string_view& tableSpecStr);
  std::istream& operator>>(std::istream& is, TableSpec& tableSpec);
  std::ostream& operator<<(std::ostream& os, const TableSpec& tableSpec);

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TTypeList, typename TFunction>
  void Table::iterate(const std::vector<ColumnNameOrIndex>& requestedColumnIds, const TFunction& func) const
  {
    static_assert(boost::mp11::mp_is_list<TTypeList>::value);

    constexpr auto EXPECTED_COLUMN_COUNT = boost::mp11::mp_size<TTypeList>::value;

    std::vector<ColumnNameOrIndex> implicitColumnIds;
    const std::vector<ColumnNameOrIndex>* columnIdsPtr;

    if (!requestedColumnIds.empty())
    {
      if (requestedColumnIds.size() > EXPECTED_COLUMN_COUNT)
      {
        THROW_CONFIG_EX("Too many columns specified (expected " << EXPECTED_COLUMN_COUNT << ").");
      }
      else if (requestedColumnIds.size() < EXPECTED_COLUMN_COUNT)
      {
        THROW_CONFIG_EX("Too few columns specified (expected " << EXPECTED_COLUMN_COUNT << ").");
      }

      columnIdsPtr = &requestedColumnIds;
    }
    else
    {
      implicitColumnIds.resize(EXPECTED_COLUMN_COUNT);
      std::iota(implicitColumnIds.begin(), implicitColumnIds.end(), std::size_t(1));
      columnIdsPtr = &implicitColumnIds;
    }

    boost::mp11::mp_repeat_c<std::tuple<const Column*>, EXPECTED_COLUMN_COUNT> columns;

    selectColumns<EXPECTED_COLUMN_COUNT>(columns, *columnIdsPtr);

    auto rowCount = getColumnSize(m_columns[0]);

    boost::mp11::mp_rename<TTypeList, std::tuple> row;

    for (std::size_t rowIndex = 0; rowIndex < rowCount; ++rowIndex)
    {
      fillTuple<EXPECTED_COLUMN_COUNT>(row, columns, rowIndex);
      func(const_cast<const decltype(row)&>(row)); // NOLINT(cppcoreguidelines-pro-type-const-cast)
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <size_t EXPECTED_COLUMN_COUNT, typename TFunction>
  void Table::iterate(const std::vector<ColumnNameOrIndex>& requestedColumnIds, const TFunction& func) const
  {
    iterate<boost::mp11::mp_repeat_c<boost::mp11::mp_list<Value>, EXPECTED_COLUMN_COUNT>, TFunction>(
        requestedColumnIds, func);
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TTypeList, typename TFunction>
  void Table::iterate(const TableSpec& tableSpec, const TFunction& func) const
  {
    try
    {
      iterate<TTypeList, TFunction>(tableSpec.columnIds, func);
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX(ex, "Error reading table '" << tableSpec.tableName << "'.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <size_t EXPECTED_COLUMN_COUNT, typename TFunction>
  void Table::iterate(const TableSpec& tableSpec, const TFunction& func) const
  {
    try
    {
      iterate<EXPECTED_COLUMN_COUNT, TFunction>(tableSpec.columnIds, func);
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX(ex, "Error reading table '" << tableSpec.tableName << "'.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TFunction>
  void Table::iterate(const TFunction& func) const
  {
    auto colCount = m_columns.size();
    if (!colCount)
      return;

    auto rowCount = getColumnSize(m_columns[0]);
    std::vector<Value> values(colCount);

    for (std::size_t row = 0; row < rowCount; row++)
    {
      for (std::size_t col = 0; col < colCount; col++)
        std::visit([&](auto& v) { values[col] = v[row]; }, m_columns[col]);

      func(const_cast<const std::vector<Value>&>(values)); // NOLINT(cppcoreguidelines-pro-type-const-cast)
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <std::size_t COLUMN_COUNT, typename TRow, typename TColumns>
  void Table::fillTuple(TRow& row, const TColumns& columns, std::size_t rowIndex)
  {
    if constexpr (COLUMN_COUNT > 0)
    {
      constexpr auto COLUMN_INDEX = COLUMN_COUNT - 1;

      auto& varColumn = *std::get<COLUMN_INDEX>(columns);

      std::visit(
          [&](auto& column) {
            auto& left = std::get<COLUMN_INDEX>(row);

            using LType = std::tuple_element_t<COLUMN_INDEX, TRow>;
            using RType = typename std::decay_t<decltype(column)>::value_type;

            if constexpr (std::is_same_v<LType, RType> || std::is_same_v<LType, Value>)
              left = column[rowIndex];
            else if constexpr (std::is_arithmetic_v<LType> && std::is_arithmetic_v<RType>)
              left = static_cast<LType>(column[rowIndex]);
            else
            {
              try
              {
                left = boost::lexical_cast<LType>(column[rowIndex]);
              }
              catch (const std::exception& ex)
              {
                THROW_EX(RuntimeException,
                    "Error converting " << typeid(column[rowIndex]).name() << " [value: " << column[rowIndex] << "] to "
                                        << typeid(LType).name() << '.');
              }
            }
          },
          varColumn);

      fillTuple<COLUMN_COUNT - 1, TRow, TColumns>(row, columns, rowIndex);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <std::size_t COLUMN_COUNT, typename TColumns>
  void Table::selectColumns(TColumns& columns, const std::vector<ColumnNameOrIndex>& columnIds) const
  {
    if constexpr (COLUMN_COUNT > 0)
    {
      auto& column = getColumn(columnIds[COLUMN_COUNT - 1]);
      std::get<COLUMN_COUNT - 1>(columns) = &column;

      selectColumns<COLUMN_COUNT - 1, TColumns>(columns, columnIds);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TKeyTraits>
  template <typename T>
  Table::Column IndexedTable<TKeyTraits>::createIndexedColumn(const std::vector<int32_t>& indexVector,
      const std::vector<T>& srcDataColumn, SymbolTable& symbolTable, const T& defaultValue)
  {
    std::vector<T> column(symbolTable.getCapacity<TKeyTraits>(), defaultValue);

    assert(indexVector.size() == srcDataColumn.size());

    for (std::size_t rowIndex = 0; rowIndex < indexVector.size(); rowIndex++)
    {
      if (indexVector[rowIndex] >= 0)
        column[indexVector[rowIndex]] = srcDataColumn[rowIndex];
    }

    return column;
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TKeyTraits>
  template <typename T>
  std::vector<int32_t> IndexedTable<TKeyTraits>::createIndexVector(const std::vector<T>& keyColumn,
      SymbolTable& symbolTable, const SymConverter& symConverter, const SymbolFilter& symFilter, bool addMissingSymbols)
  {
    std::vector<int32_t> indexVector;
    indexVector.reserve(keyColumn.size());
    std::set<int32_t> indexSet;

    for (auto& key : keyColumn)
    {
      auto inSymbol = boost::lexical_cast<StringType>(key);
      StringType outSymbol;
      int32_t index = -1;

      if constexpr (std::is_same_v<StringType, Symbol>)
      {
        symConverter.convert(inSymbol, outSymbol);

        if (symbolTable.has(outSymbol) || (addMissingSymbols && symFilter.isAccepted(outSymbol)))
          index = symbolTable.getIndex(outSymbol);
      }
      else if constexpr (std::is_same_v<StringType, SymbolVenue>)
      {
        symConverter.convert(inSymbol.symbol, outSymbol.symbol);
        outSymbol.venue = inSymbol.venue;

        if (symbolTable.has(outSymbol.symbol) || (addMissingSymbols && symFilter.isAccepted(outSymbol.symbol)))
          index = symbolTable.getIndex(outSymbol);
      }
      else if constexpr (std::is_same_v<StringType, Venue>)
      {
        outSymbol = inSymbol;
        index = symbolTable.getIndex(outSymbol);
      }
      else
      {
        static_assert(util::ALWAYS_FALSE_V<T>);
      }

      if (index > 0 && !indexSet.insert(index).second)
        THROW_CONFIG_EX("Duplicate key '" << key << "'.");

      indexVector.push_back(index);
    }

    return indexVector;
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TKeyTraits>
  template <typename T>
  typename IndexedTable<TKeyTraits>::template ColumnHandle<T> IndexedTable<TKeyTraits>::getColumnHandle(
      ColumnNameOrIndex columnNameOrIndex) const
  {
    static_assert(boost::mp11::mp_contains<ColumnTypes, T>::value);

    try
    {
      auto& column = getColumn(columnNameOrIndex);
      return ColumnHandle<T>(std::get<std::vector<T>>(column));
    }
    catch (const std::bad_variant_access&)
    {
      // TODO: need more informative message
      THROW_CONFIG_EX("Column " << toString(columnNameOrIndex) << " is not of expected type.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TKeyTraits>
  template <typename T>
  typename IndexedTable<TKeyTraits>::template ColumnHandle<T> IndexedTable<TKeyTraits>::getColumnHandle(
      const TableSpec& tableSpec) const
  {
    try
    {
      switch (tableSpec.columnIds.size())
      {
        case 0: return getColumnHandle<T>(std::size_t{1});
        case 1: return getColumnHandle<T>(tableSpec.columnIds[0]);
        default: THROW_CONFIG_EX("More than one column specified.");
      }
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX(ex, "Error reading table '" << tableSpec.tableName << "' ");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TKeyTraits>
  void IndexedTable<TKeyTraits>::createFromTable(const Table& sourceTable, SymbolTable& symbolTable,
      bool addMissingSymbols, const std::vector<Value>& defaults, const std::string_view& indexColumnName,
      const SymConverter& symConverter, const SymbolFilter& symFilter)
  {
    if (sourceTable.getColumnCount() < 2)
      THROW_CONFIG_EX("Indexed table must have at least two columns.");

    if (!defaults.empty() && defaults.size() != sourceTable.getColumnCount() - 1)
      THROW_CONFIG_EX("Wrong number of defaults specified.");

    std::size_t indexColumnIndex = 0;

    if (!indexColumnName.empty())
    {
      auto& columnNames = sourceTable.getColumnNames();

      auto itr = std::find_if(
          columnNames.begin(), columnNames.end(), [&indexColumnName](auto& n) { return n == indexColumnName; });

      if (itr == columnNames.end())
        THROW_CONFIG_EX("Index column '" << indexColumnName << "' is not in the table.");

      indexColumnIndex = itr - columnNames.begin();
    }

    auto& varKeyColumn = sourceTable.getColumn(indexColumnIndex);

    std::vector<int32_t> indexVector;

    if (std::holds_alternative<std::vector<std::string>>(varKeyColumn))
      indexVector = createIndexVector(
          std::get<std::vector<std::string>>(varKeyColumn), symbolTable, symConverter, symFilter, addMissingSymbols);
    else if (std::holds_alternative<std::vector<int64_t>>(varKeyColumn))
      indexVector = createIndexVector(
          std::get<std::vector<int64_t>>(varKeyColumn), symbolTable, symConverter, symFilter, addMissingSymbols);
    else
      THROW_CONFIG_EX("Key column must be of types TODO" << '.');

    for (std::size_t sourceColumnIndex = 0, defaultsColumnIndex = 0; sourceColumnIndex < sourceTable.getColumnCount();
         ++sourceColumnIndex)
    {
      if (sourceColumnIndex == indexColumnIndex)
        continue;

      auto column = std::visit(
          [&](auto& srcDataColumn) {
            using ValueType = typename std::decay_t<decltype(srcDataColumn)>::value_type;

            ValueType defaultValue{};

            if (!defaults.empty())
            {
              auto& varDefaultValue = defaults[defaultsColumnIndex];
              if (!std::holds_alternative<ValueType>(varDefaultValue))
                THROW_CONFIG_EX("Invalid type of default value for column " << sourceColumnIndex << '.');
              defaultValue = std::get<ValueType>(varDefaultValue);
            }

            return createIndexedColumn(indexVector, srcDataColumn, symbolTable, defaultValue);
          },
          sourceTable.getColumn(sourceColumnIndex));

      addColumn(sourceTable.getColumnNames()[sourceColumnIndex], column);

      ++defaultsColumnIndex;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  using SymbolIndexedTable = IndexedTable<SymbolTraits>;
  using VenueIndexedTable = IndexedTable<VenueTraits>;
  using SymbolVenueIndexedTable = IndexedTable<SymbolVenueTraits>;

  //------------------------------------------------------------------------------------------------------------------//

  struct TableSource
  {
    /**
     * @brief Returns a table given its name.
     *
     * @return the table.
     */
    virtual const Table& getTable(const std::string_view& name) const = 0;
    virtual const SymbolIndexedTable& getSymbolIndexedTable(const std::string_view& name) const = 0;
    virtual const VenueIndexedTable& getVenueIndexedTable(const std::string_view& name) const = 0;
    virtual const SymbolVenueIndexedTable& getSymbolVenueIndexedTable(const std::string_view& name) const = 0;
    virtual bool isTableIndexed(const std::string_view& name, SymbolKeyID indexKey) const = 0;

    template <typename TKeyTraits>
    const auto& getIndexedTable(const std::string_view& name) const
    {
      if constexpr (std::is_same_v<TKeyTraits, SymbolTraits>)
        return getSymbolIndexedTable(name);
      else if constexpr (std::is_same_v<TKeyTraits, VenueTraits>)
        return getVenueIndexedTable(name);
      else if constexpr (std::is_same_v<TKeyTraits, SymbolVenueTraits>)
        return getSymbolVenueIndexedTable(name);
      else
        static_assert(util::ALWAYS_FALSE_V<TKeyTraits>, "Unexpected type.");
    }

    template <typename TKeyTraits>
    bool isTableIndexed(const std::string_view& name) const
    {
      return isTableIndexed(name, TKeyTraits::ID);
    }
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
