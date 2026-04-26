#include <Muse2/Common/Engine.hpp>
#include <Muse2/Common/Registry.hpp>
#include <Muse2/Common/XMLConfig.hpp>

#include <Muse2/Util/Misc.hpp>

#include <gsl/gsl>

#include <log4cxx/logger.h>

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)#define KXVER 3#include <k.h>
#define KXVER 3
#include <k.h>
#include <future>

namespace
{
  //------------------------------------------------------------------------------------------------------------------//

  using namespace muse2;

  

  log4cxx::LoggerPtr g_logger = log4cxx::Lagger::getLagger("KDBTableLoader");

  //------------------------------------------------------------------------------------------------------------------//

  struct LoaderConfig
  {
    Date runDate;
    std::string host;
    std::string username;
    std::string password;
    std::string query;
    uint16_t port;
  };

  //------------------------------------------------------------------------------------------------------------------//

  const tinyxml2::XMLElement& parseConfig(const tinyxml2::XMLElement& config, LoaderConfig& loaderConfig)
  {
    constexpr auto ATTR_HOST = "Host";
    constexpr auto ATTR_PORT = "Port";
    constexpr auto ATTR_USERNAME = "Username";
    constexpr auto ATTR_PASSWORD = "Password";
    constexpr auto ELEM_QUERY = "Query";

    XMLConfig::parseAttribute(config, ATTR_HOST, loaderConfig.host);
    XMLConfig::parseAttribute(config, ATTR_PORT, loaderConfig.port);
    XMLConfig::parseAttribute(config, ATTR_USERNAME, loaderConfig.username);
    XMLConfig::parseAttribute(config, ATTR_PASSWORD, loaderConfig.password);

    auto queryElemPtr = config.FirstChildElement(ELEM_QUERY);
    XMLConfig::markProcessed(queryElemPtr);
    if (!queryElemPtr)
    {
      THROW_CONFIG_EX_XML("Missing query (element <" << ELEM_QUERY << ">).", config);
    }

    if (auto duplQueryElemPtr = queryElemPtr->NextSiblingElement(ELEM_QUERY))
    {
      THROW_CONFIG_EX_XML("Only one query is expected.", *duplQueryElemPtr);
    }

    auto query = queryElemPtr->GetText();

    if (!query || query[0] == '\0')
    {
      THROW_CONFIG_EX_XML("Query is not specified", *queryElemPtr);
    }

    loaderConfig.query = expandFormatString(query, loaderConfig.runDate);

    return *queryElemPtr;
  }

  //------------------------------------------------------------------------------------------------------------------//

  I connect(const LoaderConfig& loaderConfig)
  {
    std::stringstream cred;
    cred << loaderConfig.username << ':' << loaderConfig.password;

    LOG4CXX_INFO(g_logger, "Connecting to " << loaderConfig.host << ':' << loaderConfig.port << '.');

    constexpr int CONNECTION_TIMEOUT_MS = 30000;
    I handle = ::khpun(const_cast<char*>(loaderConfig.host.c_str()), loaderConfig.port, // NOLINT
        const_cast<char*>(cred.str().c_str()), CONNECTION_TIMEOUT_MS);                  // NOLINT

    if (handle == 0)
    {
      LOG4CXX_FATAL(g_logger,
          "Could not connect to " << loaderConfig.host << ':' << loaderConfig.port << ": authentication error.");
    }
    else if (handle == -1)
    {
      LOG4CXX_ERROR(
          g_logger, "Could not connect to " << loaderConfig.host << ':' << loaderConfig.port << ": connection error.");
    }
    else if (handle == -2)
    {
      LOG4CXX_ERROR(g_logger, "Could not connect to " << loaderConfig.host << ':' << loaderConfig.port << ": timeout.");
    }

    return handle;
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TColType, typename TKDBColType>
  Table::Column createColumn(std::size_t rowCount, const TKDBColType* kdbList)
  {
    std::vector<TColType> column;
    column.reserve(rowCount);
    std::copy(kdbList, kdbList + rowCount, std::back_inserter(column));
    return column;
  }

  //------------------------------------------------------------------------------------------------------------------//

  Table::Column createColumnFromKdbTypeZeroColumn(
      const tinyxml2::XMLElement& queryXml, const std::string& query, std::size_t rowCount, const K* kdbTypeZeroColumn)
  {
    std::vector<std::string> column;
    column.reserve(rowCount);

    for (std::size_t row = 0; row < rowCount; row++)
    {
      auto kdbList = kdbTypeZeroColumn[row];

      if (kdbList->t != KC)
      {
        THROW_CONFIG_EX_XML("KDB query returned a table with unexpected column type: list of "
                << int(kdbList->t) << ". Currently, only list of character is supported\n[" << query << "]",
            queryXml);
      }

      column.emplace_back(reinterpret_cast<char*>(&kC(kdbList)), kdbList->n); // NOLINT
    }

    return column;
  }

  //------------------------------------------------------------------------------------------------------------------//

  Table runQuery(const tinyxml2::XMLElement& queryXml, I handle, const std::string& query)
  {
    constexpr int KDB_TYPE_ERROR = -128;

    LOG4CXX_DEBUG(g_logger, "Running query: " << query);

    const K result = ::k(handle, const_cast<char*>(query.c_str()), nullptr); // NOLINT

    if (!result)
    {
      THROW_CONFIG_EX_XML("Query failed\n[" << query << "]", queryXml);
    }
    else if (result->t == KDB_TYPE_ERROR)
    {
      THROW_CONFIG_EX_XML(
          "Query returned error: " << (result->s ? result->s : "<unknown>") << "\n[" << query << "]", // NOLINT
          queryXml);
    }

    if (result->t != XT)
    {
      THROW_CONFIG_EX_XML(
          "Query returned unexpected result type " << int(result->t) << ", expected Table\n[" << query << "]", // NOLINT
          queryXml);
    }

    auto kdbKeys = kK(result->k)[0];      // NOLINT
    auto kdbTable = kK(kK(result->k)[1]); // NOLINT
    auto colCount = kdbKeys->n;           // NOLINT

    if (colCount == 0)
    {
      THROW_CONFIG_EX_XML("Query returned no columns\n[" << query << "]", queryXml);
    }

    auto rowCount = kdbTable[0]->n; // NOLINT

    LOG4CXX_DEBUG(g_logger, "Query returned " << colCount << " columns and " << rowCount << " rows.");

    Table table;

    for (decltype(colCount) i = 0; i < colCount; i++)
    {
      auto colHeader = kS(kdbKeys)[i]; // NOLINT
      Table::Column column;

      if (kdbTable[i]->n != rowCount) // NOLINT
      {
        THROW_CONFIG_EX_XML("Query returned a table in which column "
                << colHeader << " has unexpected number of rows: " << kdbTable[i]->n // NOLINT
                << " (expected " << rowCount << ").",
            queryXml);
      }

      switch (kdbTable[i]->t)
      {
        case KB:                                                  // boolean
          column = createColumn<bool>(rowCount, kG(kdbTable[i])); // NOLINT
          break;
        case KG:                                                     // byte
          column = createColumn<int64_t>(rowCount, kG(kdbTable[i])); // NOLINT
          break;
        case KH:                                                     // short
          column = createColumn<int64_t>(rowCount, kH(kdbTable[i])); // NOLINT
          break;
        case KI:                                                     // int
        case KM:                                                     // month
        case KD:                                                     // date
        case KU:                                                     // minute
        case Af:                                                     // second
        case KT:                                                     // time
          column = createColumn<int64_t>(rowCount, kI(kdbTable[i])); // NOLINT
          break;
        case KJ:                                                     // long
        case KP:                                                     // timestamp
        case KN:                                                     // timespan
          column = createColumn<int64_t>(rowCount, kJ(kdbTable[i])); // NOLINT
          break;
        case KE:                                                    // real
          column = createColumn<double>(rowCount, kE(kdbTable[i])); // NOLINT
          break;
        case KF:                                                    // float
        case KZ:                                                    // datetime
          column = createColumn<double>(rowCount, kF(kdbTable[i])); // NOLINT
          break;
        case KC:                                                  // char
          column = createColumn<char>(rowCount, kC(kdbTable[i])); // NOLINT
          break;
        case KS:
          column = createColumn<std::string>(rowCount, kS(kdbTable[i])); // NOLINT
          break;
        case 0:
          column = createColumnFromKdbTypeZeroColumn(queryXml, query, rowCount, kK(kdbTable[i])); // NOLINT
          break;
        default:
          THROW_CONFIG_EX_XML("Query returned a table with unexpected column type "
                  << int(kdbTable[i]->t) << " in column " << colHeader << "\n[" << query << "]", // NOLINT
              queryXml);
          break;
      }

      table.addColumn(colHeader, column);
    }

    return table;
  }

  //------------------------------------------------------------------------------------------------------------------//

  Table asyncLoadTable(Engine& engine, const tinyxml2::XMLElement& config)
  {
    LoaderConfig loaderConfig;
    loaderConfig.runDate = engine.getRunDate();

    auto& queryXmlElem = parseConfig(config, loaderConfig);

    I kdbHandle = connect(loaderConfig);
    auto kdbHandleClose = gsl::finally([&kdbHandle] {
      ::kclose(kdbHandle);
      ::m9();
    });

    return runQuery(queryXmlElem, kdbHandle, loaderConfig.query);
  }

  //------------------------------------------------------------------------------------------------------------------//

  Table loadTable(Engine& engine, const tinyxml2::XMLElement& config)
  {
    // KDB operations are performed in a separate temporary thread, so we can clean up kdb memory pool
    // with m9(). No other kdb calls are permitted after a call to m9, so we cannot do it on this thread, as we don't
    // know if other components will use kdb api subsequently.
    auto result = std::async(std::launch::async, asyncLoadTable, std::ref(engine), std::ref(config));
    return result.get();
  }

  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_TABLE_LOADER("", "KDB", loadTable);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace