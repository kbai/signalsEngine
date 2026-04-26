#include <Muse2/Common/Engine.hpp>
#include <Muse2/Common/XMLConfig.hpp>

#include <log4cxx/logger.h>

#include <soci/mysql/soci-mysql.h>
#include <soci/soci.h>

namespace
{
  struct LoaderConfig
  {
    const static constexpr muse2::Clock::Duration DEFAULT_CONN_TIMEOUT = std::chrono::seconds(5);
    const static constexpr muse2::Clock::Duration DEFAULT_READ_TIMEOUT = std::chrono::seconds(5);
    muse2::Date runDate;
    std::string host;
    std::string userName;
    std::string password;
    std::stringCdb;
    std::string query;
    bool withSsl = false;
    std::uint16_t port;
    muse2::Clock::Duration connectTimeout = DEFAULT_CONN_TIMEOUT;
    muse2::Clock::Duration readTimeout = DEFAULT_READ_TIMEOUT;
  };

  const tinyxml2::XMLElement& parseConfig(const tinyxml2::XMLElement& config, LoaderConfig& loaderConfig)
  {
    constexpr auto ATTR_HOST = "Host";
    constexpr auto ATTR_PORT = "Port";
    constexpr auto ATTR_USERNAME = "Username";
    constexpr auto ATTR_PASSWORD = "Password";
    constexpr auto ATTR_DB = "Database";
    constexpr auto ATTR_CONNECT_TIMEOUT = "ConnectTimeout";
    constexpr auto ATTR_READ_TIMEOUT = "ReadTimeout";
    constexpr auto ELEM_QUERY = "Query";

    muse2::XMLConfig::parseAttribute(config, ATTR_HOST, loaderConfig.host);
    muse2::XMLConfig::parseAttribute(config, ATTR_PORT, loaderConfig.port);
    muse2::XMLConfig::parseAttribute(config, ATTR_USERNAME, loaderConfig.userName);
    muse2::XMLConfig::parseAttribute(config, ATTR_PASSWORD, loaderConfig.password);
    muse2::XMLConfig::parseAttribute(config, ATTR_DB, loaderConfig.db);
    muse2::XMLConfig::parseAttribute(
        config, ATTR_CONNECT_TIMEOUT, loaderConfig.connectTimeout, LoaderConfig::DEFAULT_CONN_TIMEOUT);
    muse2::XMLConfig::parseAttribute(
        config, ATTR_READ_TIMEOUT, loaderConfig.readTimeout, LoaderConfig::DEFAULT_READ_TIMEOUT);

    const auto* queryElemPtr = config.FirstChildElement(ELEM_QUERY);
    muse2::XMLConfig::markProcessed(queryElemPtr);
    if (!queryElemPtr)
    {
      THROW_CONFIG_EX_XML("Missing query (element <" << ELEM_QUERY << ">).", config);
    }

    const auto* query = queryElemPtr->GetText();

    if (!query || query[0] == '\0')
    {
      THROW_CONFIG_EX_XML("Query is not specified", *queryElemPtr);
    }

    loaderConfig.query = muse2::expandFormatString(query, loaderConfig.runDate);

    return *queryElemPtr;
  }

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

  class MySQLLoader
  {
  public:
    MySQLLoader(const tinyxml2::XMLElement& queryXml, LoaderConfig config)
      : m_queryXml(queryXml), m_logger(log4cxx::Logger::getLogger("MySQLTableLoader")), m_config(std::move(config))
    {}

    void connect()
    {
      try
      {
        m_session = std::make_unique<soci::session>(soci::mysql, buildConnectString());
      }
      catch (const std::exception& e)
      {
        THROW_CONFIG_EX_XML("Error connecting to the database, error message: " << e.what(), m_queryXml);
      }
    }

    muse2::Table runQuery()
    {
      assert(m_session);
      LOG4CXX_DEBUG(m_logger, "Running query: " << m_config.query);
      soci::rowset<soci::row> rs = (m_session->prepare << m_config.query);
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
              THROW_CONFIG_EX_XML("Query returned a table with unexpected column type "
                      << props.get_data_type() << " in column " << colNames[i] << "\n[" << m_config.query
                      << "]", // NOLINT
                  m_queryXml);
              break;
          }
        }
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

  private:
    std::string buildConnectString() const
    {
      std::stringstream ss;
      ss << "db=" << m_config.db << " user=" << m_config.userName << " password=" << m_config.password
         << " host=" << m_config.host << " port=" << m_config.port
         << " connect_timeout=" << std::chrono::duration_cast<std::chrono::seconds>(m_config.connectTimeout).count()
         << " read_timeout=" << std::chrono::duration_cast<std::chrono::seconds>(m_config.readTimeout).count();
      return ss.str();
    }

    const tinyxml2::XMLElement& m_queryXml;
    log4cxx::LoggerPtr m_logger;
    LoaderConfig m_config;
    std::unique_ptr<soci::session> m_session;
  };
} //end namespace

namespace
{
  //------------------------------------------------------------------------------------------------------------------//

  using namespace muse2;

  //------------------------------------------------------------------------------------------------------------------//

  Table loadTable([[maybe_unused]] Engine& engine, const tinyxml2::XMLElement& config)
  {
    LoaderConfig loaderConfig;
    const auto& queryXmlElem = parseConfig(config, loaderConfig);
    MySQLLoader mysqLoader(queryXmlElem, loaderConfig);
    mysqLoader.connect();
    return mysqLoader.runQuery();
  }

  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_TABLE_LOADER("", "MySQL", loadTable);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace