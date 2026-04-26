#include "Common/DbUtils.hpp"

#include "Common/DbUtils.hpp"

#include <Muse2/Common/Engine.hpp>
#include <Muse2/Common/XMLConfig.hpp>

#include <log4cxx/logger.h>

#include <soci/odbc/soci-odbc.h>
#include <soci/soci.h>

namespace
{
  class OdbcLoader
  {
  public:
    OdbcLoader(const tinyxml2::XMLElement& config, const muse2::Date& date)
      : m_logger(log4cxx::Logger::getLogger("ODBCLoader")), m_runDate(date)
    {
      constexpr auto ATTR_CS = "ConnectionString";
      constexpr auto ATTR_QUERY = "Query";
      muse2::XMLConfig::parseAttribute(config, ATTR_CS, m_connectionString);

      std::string query;
      muse2::XMLConfig::parseAttribute(config, ATTR_QUERY, query);
      processQuery(query);
    }

    void connect()
    {
      try
      {
        LOG4CXX_DEBUG(m_logger, "Connecting to ODBC: " << m_connectionString);
        m_session = std::make_unique<soci::session>(soci::odbc, m_connectionString);
      }
      catch (const soci::odbc_soci_error& e)
      {
        LOG4CXX_ERROR(m_logger,
            "\nODBC Error Code: " << e.odbc_error_code() << "\n"
                                  << "Native Error Code: " << e.native_error_code() << "\n"
                                  << "SOCI Message: " << e.what() << "\n"
                                  << "ODBC Message: " << e.odbc_error_message() << "\n");

        THROW_CONFIG_EX("Error connecting to the database, error message: " << e.what());
      }
      catch (const std::exception& e)
      {
        THROW_CONFIG_EX("Error connecting to the database, error message: " << e.what());
      }
    }

    muse2::Table runQuery()
    {
      assert(m_session);

      LOG4CXX_DEBUG(m_logger, "Running query: " << m_query);
      soci::rowset<soci::row> rs = (m_session->prepare << m_query);

      return muse2::rowsetToTable(rs);
    }

  private:
    void processQuery(const std::string& query)
    {
      m_query = query;
      for (size_t pos; (pos = m_query.find("%YESTERDAY%")) != std::string::npos;)
      {
        m_query.replace(pos, 11, dateToStr(dayBefore(m_runDate)));
      }
    }

    std::string dateToStr(muse2::Date date)
    {
      std::stringstream ss;
      ss << date;
      return ss.str();
    }

    muse2::Date dayBefore(const muse2::Date& date) const
    {
      return muse2::Date(date::sys_days(date) - std::chrono::days(1));
    }

    log4cxx::LoggerPtr m_logger;
    std::unique_ptr<soci::session> m_session;

    muse2::Date m_runDate;
    std::string m_connectionString;
    std::string m_query;
  };
} //end namespace

namespace
{
  //------------------------------------------------------------------------------------------------------------------//

  using namespace muse2;

  //------------------------------------------------------------------------------------------------------------------//

  Table loadTable(Engine& engine, const tinyxml2::XMLElement& config)
  {
    OdbcLoader odbcLoader(config, engine.getRunDate());
    odbcLoader.connect();
    return odbcLoader.runQuery();
  }

  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_TABLE_LOADER("", "ODBC", loadTable);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace