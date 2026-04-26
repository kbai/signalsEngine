#include "DbUtils.hpp"

#include <Muse2/Common/Table.hpp>

namespace muse2
{
  template <typename T, typename HashType = std::unordered_map<std::size_t, muse2::Table::Column>,
      typename RetType = std::vector<T>>
  RetType& findOrCreate(std::size_t i, HashType& hash)
  {
    auto it = hash.find(i);
    if (it == hash.end())
    {
      auto insRes = hash.emplace(i, RetType());
      it = insRes.first;
    }
    typename HashType::mapped_type& col = it->second;
    return std::get<RetType>(col);
  }

  template <typename T, typename NativeType = T,
      typename HashType = std::unordered_map<std::size_t, muse2::Table::Column>, typename DbIterType>
  void insertValue(std::size_t i, HashType& hash, DbIterType& it)
  {
    auto& vect = findOrCreate<T>(i, hash);
    T value;
    if (std::is_arithmetic_v<NativeType>)
    {
      value = boost::numeric_cast<T>(it->template get<NativeType>(i));
    }
    else
    {
      value = it->template get<NativeType>(i);
    }
    vect.emplace_back(value);
  }

  Table rowsetToTable(const soci::rowset<soci::row>& rs)
  {
    std::unordered_map<std::size_t, muse2::Table::Column> columns;
    std::vector<std::string> colNames;

    const auto firstRow = rs.begin();
    if (firstRow != rs.end())
    {
      auto colNum = firstRow->size();
      columns.reserve(colNum);
      colNames.reserve(colNum);
      for (std::size_t i = 0; i < colNum; ++i)
      {
        const soci::column_properties& props = firstRow->get_properties(i);
        colNames.emplace_back(props.get_name());
      }
    }
    uint32_t count = 0;
    for (soci::rowset<soci::row>::const_iterator it = firstRow; it != rs.end(); ++it)
    {
      for (std::size_t i = 0; i != it->size(); ++i)
      {
        const soci::column_properties& props = it->get_properties(i);
        switch (props.get_data_type())
        {
          case soci::dt_string:
          {
            insertValue<std::string>(i, columns, it);
          }
          break;
          case soci::dt_double:
          {
            insertValue<double>(i, columns, it);
          }
          break;
          case soci::dt_integer: insertValue<std::int64_t, int>(i, columns, it); break;
          case soci::dt_long_long: insertValue<std::int64_t, long long>(i, columns, it); break; //NOLINT
          case soci::dt_unsigned_long_long:
            insertValue<std::int64_t, unsigned long long>(i, columns, it); //NOLINT
            break;
          case soci::dt_date: [[fallthrough]];
          case soci::dt_blob: [[fallthrough]];
          case soci::dt_xml:
            THROW_CONFIG_EX("Query returned a table with unexpected column type "
                << props.get_data_type() << " in column " << colNames[i] << "\n["
                << "]"); // NOLINT
            break;
        }
      }
      count++;
    }

    muse2::Table table;

    for (std::size_t index = 0; index < columns.size(); ++index)
    {
      auto it = columns.find(index);
      if (it != columns.end())
      {
        table.addColumn(colNames[index], std::move(columns[index]));
      }
    }
    return table;
  }
} // namespace muse2