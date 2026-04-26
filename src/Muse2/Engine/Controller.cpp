#include "Controller.hpp"

#include "SigCacheNode.hpp"

#include <Muse2/Common/Exception.hpp>
#include <Muse2/Common/Registry.hpp>
#include <Muse2/Common/XMLConfig.hpp>

#include <Muse2/Util/Opt.hpp>
#include <Muse2/Util/String.hpp>

#include <boost/interprocess/shared_memory_object.hpp>
#include <date/tz.h>
#include <log4cxx/logger.h>
#include <tinyxml2.h>

#include <algorithm>
#include <cctype>
#include <cstdarg>
#include <dlfcn.h>
#include <iomanip>
#include <mutex>
#include <numa.h>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  namespace
  {
    //----------------------------------------------------------------------------------------------------------------//

    constexpr Symbology DEFAULT_SYMBOLOGY = "ETS";

    log4cxx::LoggerPtr g_logger = log4cxx::Logger::getLogger("Controller");

    const std::string UNNAMED_NODE_NAME = "<unnamed>";

    constexpr auto ELEM_TABLES = "Tables";
    constexpr auto ELEM_TABLE = "Table";
    constexpr auto ATTR_TABLE_INDEX = "Index";

    constexpr auto ATTRVAL_SYMBOL = "symbol";
    constexpr auto ATTRVAL_VENUE = "venue";
    constexpr auto ATTRVAL_SYMBOLVENUE = "symbolvenue";

    //----------------------------------------------------------------------------------------------------------------//
  } // namespace

  //------------------------------------------------------------------------------------------------------------------//

  // NOLINTNEXTLINE(readability-identifier-naming)
  void numa_error(char*)
  {
    auto error = "NUMA error.. Did you specify inexistent NUMA node?";
    LOG4CXX_FATAL(g_logger, error);
    std::cerr << error << std::endl;
    exit(1);
  }

  //------------------------------------------------------------------------------------------------------------------//

  // NOLINTNEXTLINE(readability-identifier-naming, cert-dcl50-cpp)
  void numa_warn(int, char* format, ...)
  {
    constexpr std::size_t BUF_SIZE = 1024;
    char buf[BUF_SIZE];

    va_list args;
    va_start(args, format);
    vsnprintf(buf, BUF_SIZE, format, args);
    va_end(args);

    std::stringstream ss;
    ss << "NUMA [" << buf << "].";
    LOG4CXX_WARN(g_logger, ss.str());
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::setNumaNode(const XMLConfig& config)
  {
    auto rootElemPtr = config.document.RootElement();
    if (rootElemPtr == nullptr)
    {
      THROW_CONFIG_EX("Empty configuration file '" << config.getFileName() << "'.");
    }

    int numaNode;
    muse2::XMLConfig::parseAttribute(*rootElemPtr, "NumaNode", numaNode, -1);

    if (numaNode >= 0)
    {
      LOG4CXX_INFO(g_logger, "Setting NUMA node to " << numaNode << '.');
      ::bitmask* bm = numa_bitmask_alloc(::numa_num_configured_nodes());
      ::numa_bitmask_setbit(bm, numaNode);
      ::numa_bind(bm);
      ::numa_bitmask_free(bm);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  const Node Controller::EMPTY_NODE;

  //------------------------------------------------------------------------------------------------------------------//

  Controller::Controller(const std::string_view& instance, StartupMode startupMode, const XMLConfig& xmlConfig,
      std::optional<Date> runDate, const std::string_view& symbolRange, std::function<void()> stopFunc)
    : m_logger(log4cxx::Logger::getLogger("controller")),
      m_runDate(runDate ? runDate.value() : Date()),
      m_instance(instance),
      m_startupMode(startupMode),
      m_stopFunc(std::move(stopFunc)),
      m_symbolFilter(symbolRange)
  {
    try
    {
      LOG4CXX_INFO(m_logger, "==================== STARTING ====================");

      m_configPtr = xmlConfig.document.RootElement();

      // Verify root element
      constexpr auto ELEM_MUSE2 = "Muse2";
      if (m_configPtr->Name() != std::string(ELEM_MUSE2))
      {
        THROW_CONFIG_EX_XML("Root element must be <" << ELEM_MUSE2 << ">.", *m_configPtr);
      }

      XMLConfig::markProcessed(m_configPtr);

      parseGeneralConfig(*m_configPtr);
      setDateAndClock(*m_configPtr);
      buildFormatMap();
      loadTables(*m_configPtr);
      createSymbolTable(*m_configPtr);
      parseCachesConfig(*m_configPtr);
      parsePriceBookConfig(*m_configPtr);
      loadSharedLibs(*m_configPtr);
      createSymConverters(*m_configPtr);
      createIndexedTables(*m_configPtr);

      auto nodesElemPtr = m_configPtr->FirstChildElement("Nodes");
      XMLConfig::markProcessed(nodesElemPtr);

      if (nodesElemPtr)
        createNodes(*nodesElemPtr);
      // construct CGraph

      const auto& cgConfigPtr = m_configPtr->FirstChildElement("CGraph");
      XMLConfig::markProcessed(cgConfigPtr);
      if (cgConfigPtr)
      {
          std::cout << "creating CGraph!" << std::endl;
          m_cgraph = std::make_unique<muse2::cg::CGEngine>(*this, *cgConfigPtr);
          m_cgraph->initializeGraph();
          std::cout << "CGraph CREATED!" << std::endl;

      }
      else
      {
          std::cout << "no cgraph found!" << std::endl;
      }
      // end CGraph
      xmlConfig.checkForUnprocessed();
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX(ex, "Initialization failed.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  Controller::~Controller() noexcept
  {
    stop();
    //unloadSharedLibs();
    LOG4CXX_INFO(m_logger, "====================== END =======================");
  }

  //------------------------------------------------------------------------------------------------------------------//

  extern "C" using InitMuseLib = void(*)(Registry&);

  void Controller::loadSharedLibs(const tinyxml2::XMLElement& config)
  {
    constexpr auto ELEM_LIBS = "Libs";
    constexpr auto ELEM_LIB = "Lib";
    constexpr auto LIB_INIT_FUNC_NAME = "initMuseLib";

    auto libsElemPtr = config.FirstChildElement(ELEM_LIBS);
    XMLConfig::markProcessed(libsElemPtr);

    if (!libsElemPtr)
      return;

    if (auto dupElemPtr = libsElemPtr->NextSiblingElement(ELEM_LIBS))
    {
      THROW_CONFIG_EX_XML("Duplicate element " << ELEM_LIBS << '.', *dupElemPtr);
    }

    for (auto libElemPtr = libsElemPtr->FirstChildElement(ELEM_LIB); libElemPtr;
         libElemPtr = libElemPtr->NextSiblingElement(ELEM_LIB))
    {
      XMLConfig::markProcessed(libElemPtr);

      auto lib = libElemPtr->GetText();

      if (!lib)
      {
        THROW_CONFIG_EX_XML("Empty element " << ELEM_LIB << '.', *libElemPtr);
      }

      LOG4CXX_INFO(m_logger, "Loading " << lib << "...");

      auto dlHandle = dlopen(lib, RTLD_NOW | RTLD_LOCAL | RTLD_NOLOAD); // NOLINT(hicpp-signed-bitwise)

      if (!dlHandle)
      {
        dlHandle = dlopen(lib, RTLD_NOW | RTLD_LOCAL); // NOLINT(hicpp-signed-bitwise)

        if (!dlHandle)
        {
          THROW_CONFIG_EX("Could not load library '" << lib << "' [" << dlerror() << "].");
        }

        auto f = reinterpret_cast<InitMuseLib>(dlsym(dlHandle, LIB_INIT_FUNC_NAME)); // NOLINT
        if (!f)
        {
          THROW_CONFIG_EX_XML("Library '" << lib << "' does not export " << LIB_INIT_FUNC_NAME << '.', config);
        }

        f(getRegistry());
      }

      m_dlHandles.push_back(dlHandle);

      LOG4CXX_INFO(m_logger, "Loaded " << lib << '.');
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

 
  void Controller::unloadSharedLibs() noexcept
  {
    for (auto dlHandle : m_dlHandles)
      ::dlclose(dlHandle);
  }

  //------------------------------------------------------------------------------------------------------------------//

  PriceBookLVC& Controller::getPriceBookLvc()
  {
    if (_likely(m_havePriceBooks))
      return m_priceBookLvc;
    else
      THROW_CONFIG_EX_XML("Price Book is not configured.", *m_configPtr);
  }

  //------------------------------------------------------------------------------------------------------------------//

  // TODO: make sure it's given out once
  PriceBook& Controller::getPriceBookForWriting(SymbolVenueIndex symbolVenueIndex)
  {
    if (_likely(m_havePriceBooks))
    {
      std::scoped_lock lock(m_priceBookGivenForWritingMutex);
      if (true||!m_priceBookGivenForWriting[symbolVenueIndex])
      {
        m_priceBookGivenForWriting[symbolVenueIndex] = true;
        return m_priceBooks[symbolVenueIndex];
      }
      else
      {
        THROW_EX(RuntimeException,
            "Price Book for symbol " << m_symbolTable.getSymbolVenue(symbolVenueIndex)
                                     << " is already requested for writing.");
      }
    }
    else
    {
      THROW_CONFIG_EX_XML("Price Books are not configured.", *m_configPtr);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  const std::vector<PriceBook>& Controller::getPriceBooks() const
  {
    if (_likely(m_havePriceBooks))
      return m_priceBooks;
    else
      THROW_CONFIG_EX_XML("Price Books are not configured.", *m_configPtr);
  }

  //------------------------------------------------------------------------------------------------------------------//

  ConsPriceBook& Controller::getConsPriceBookForWriting(SymbolIndex symbolIndex)
  {
    if (_likely(m_haveConsPriceBooks))
    {
      std::scoped_lock lock(m_consPriceBookGivenForWritingMutex);
      if (true || !m_consPriceBookGivenForWriting[symbolIndex])
      {
        m_consPriceBookGivenForWriting[symbolIndex] = true;
        return m_consPriceBooks[symbolIndex];
      }
      else
      {
        THROW_EX(RuntimeException,
            "Consolidated Price Book for symbol " << m_symbolTable.getSymbol(symbolIndex)
                                                  << " is already requested for writing.");
      }
    }
    else
    {
      THROW_CONFIG_EX_XML("Consolidated Price Books are not configured.", *m_configPtr);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//


  const std::vector<ConsPriceBook>& Controller::getConsPriceBooks() const
  {
    if (_likely(m_haveConsPriceBooks))
      return m_consPriceBooks;
    else
      THROW_CONFIG_EX_XML("Consolidated Price Books are not configured.", *m_configPtr);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::createNodes(const tinyxml2::XMLElement& config)
  {
    for (auto elemPtr = config.FirstChildElement(); elemPtr; elemPtr = elemPtr->NextSiblingElement())
    {
      XMLConfig::markProcessed(elemPtr);

      auto type = elemPtr->Name();
      assert(type && *type);

      if (type[0] == '_')
        continue;

      LOG4CXX_INFO(m_logger, "Creating node type '" << type << "'...");

      try
      {
        m_nodes.emplace_back(getRegistry().createNode(type, *this, *elemPtr));
      }
      catch (const std::exception& ex)
      {
        RETHROW_CONFIG_EX_XML(ex, "Error creating node type '" << type << "'.", *elemPtr);
      }
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::callSignalRegCallbacks()
  {
    std::size_t startIndex = 0;

    while (true)
    {
      auto sigCount = m_sigInfos.size();
      if (sigCount == startIndex)
        break;

      for (std::size_t i = startIndex; i < sigCount; i++)
      {
        auto& sigInfo = *m_sigInfos[i];

        for (auto& nodePtr : m_nodes)
        {
          try
          {
            // We don't want to call onSignalReg() on the nodes that publish this signal to prevent loops
            if (std::find(sigInfo.nodeOutput.begin(), sigInfo.nodeOutput.end(), nodePtr.get())
                == sigInfo.nodeOutput.end())
              nodePtr->onSignalReg(sigInfo.sigName, sigInfo.sigTypeInfo->sigType, sigInfo.sigDims);
          }
          catch (const std::exception& ex)
          {
            RETHROW_EX(
                ex, RuntimeException, "Error calling onSignalReg callback on node '" << nodePtr->getName() << "'.");
          }
        }
      }

      startIndex = sigCount;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::setDateAndClock(const tinyxml2::XMLElement& config)
  {
    constexpr auto ATTR_RUN_DATE = "RunDate";
    constexpr auto ATTR_TIME_ZONE = "TimeZone";

    //
    // Timezone
    //
    std::string timeZoneName;

    XMLConfig::parseAttribute(config, ATTR_TIME_ZONE, timeZoneName, std::string());

    const date::time_zone* tz;

    if (timeZoneName.empty())
    {
      tz = date::current_zone();
    }
    else
    {
      try
      {
        tz = date::locate_zone(timeZoneName);
      }
      catch (...)
      {
        THROW_CONFIG_EX_XML("Time zone '" << timeZoneName << "' is not found.", config);
      }
    }

    //
    // RunDate
    //
    if (!m_runDate.ok())
    {
      auto isDefaultDate = XMLConfig::parseAttribute(config, ATTR_RUN_DATE, m_runDate,
          Date{date::floor<date::days>(tz->to_local(std::chrono::system_clock::now()))});
      if (isDefaultDate && m_isBulletTimeMode)
      {
        LOG4CXX_WARN(m_logger,
            "RunDate is not specified when running in bullet-time mode."
            " Using today's date.");
      }
    }

    //
    // Start of day
    //
    m_clockPtr = std::make_unique<Clock>(
        m_isBulletTimeMode, std::chrono::time_point_cast<Clock::Duration>(date::sys_days(m_runDate)));

    //
    // Find tz offset
    //
    auto dd = date::sys_days{m_runDate};

    auto tztime = date::zoned_time{tz, dd};
    auto utctime = date::zoned_time{"Etc/UTC", dd};

    m_outputTimeShift = std::chrono::duration_cast<Clock::Duration>(tztime.get_local_time() - utctime.get_local_time());

    LOG4CXX_INFO(m_logger, "Dates:\n  RunDate: " << m_runDate << "\n  OutputTimeShift: " << m_outputTimeShift);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::loadTables(const tinyxml2::XMLElement& config)
  {
    auto tablesElemPtr = config.FirstChildElement(ELEM_TABLES);
    XMLConfig::markProcessed(tablesElemPtr);
    if (!tablesElemPtr)
      return;

    for (auto tableElemPtr = tablesElemPtr->FirstChildElement(ELEM_TABLE); tableElemPtr;
         tableElemPtr = tableElemPtr->NextSiblingElement(ELEM_TABLE))
    {
      loadTable(*tableElemPtr);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::loadTable(const tinyxml2::XMLElement& tableElem)
  {
    constexpr auto ATTR_NAME = "Name";
    constexpr auto ATTR_LOG_TABLE = "Log";
    constexpr auto ATTR_FAIL_IF_SHORTER_THAN = "FailIfShorterThan";

    XMLConfig::markProcessed(&tableElem);

    std::string tableName;
    XMLConfig::parseAttribute(tableElem, ATTR_NAME, tableName);

    Table table;

    try
    {
      for (auto tableLoaderElemPtr = tableElem.FirstChildElement(); tableLoaderElemPtr;
           tableLoaderElemPtr = tableLoaderElemPtr->NextSiblingElement())
      {
        auto nstype = tableLoaderElemPtr->Name();
        assert(nstype && *nstype);

        if (*nstype == '_')
          continue;

        auto ctable = getRegistry().loadTable(nstype, *this, *tableLoaderElemPtr);
        XMLConfig::markProcessed(tableLoaderElemPtr);

        try
        {
          table += std::move(ctable);
        }
        catch (const std::exception& ex)
        {
          RETHROW_CONFIG_EX_XML(ex, "Cannot append to table '" << tableName << "'.", *tableLoaderElemPtr);
        }
      }
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX_XML(ex, "Error loading table '" << tableName << "'.", tableElem);
    }

    auto itr = m_tables.emplace(tableName, std::move(table));

    if (!itr.second)
    {
      THROW_CONFIG_EX_XML("Duplicate table '" << tableName << "' configured.", tableElem);
    }

    auto& insTable = itr.first->second;

    LOG4CXX_INFO(m_logger,
        "Loaded table '" << tableName << "' - " << insTable.getColumnCount() << " columns, " << insTable.getRowCount()
                         << " rows.");

    bool log;
    XMLConfig::parseAttribute(tableElem, ATTR_LOG_TABLE, log, false);

    if (log)
      logTable(tableName);

    uint32_t minLength;
    bool checkLength = XMLConfig::parseAttribute(tableElem, ATTR_FAIL_IF_SHORTER_THAN, minLength, uint32_t(0));

    if (checkLength)
    {
      if (insTable.getRowCount() < minLength)
        THROW_CONFIG_EX("Table '" << tableName << "' is required to have at least " << minLength << " rows.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//



  void Controller::logTable(const std::string_view& tableName) const
  {
    std::stringstream ss;

    auto& table = getTable(tableName);
    auto& names = table.getColumnNames();

    ss << "Table: " << tableName << '\n';
    ss << util::joinStrings(names, ",");
    ss << "\n-----------------------------------";

    table.iterate([&](auto& row) {
      ss << '\n';
      bool needComma = false;

      for (auto& value : row)
      {
        if (needComma)
          ss << ',';
        else
          needComma = true;

        std::visit([&](auto& v) { ss << v; }, value);
      }
    });

    ss << "\n-----------------------------------";

    LOG4CXX_INFO(m_logger, ss.str());
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::createIndexedTables(const tinyxml2::XMLElement& config)
  {
    assert(m_symbolTable.isInitialized());

    auto tablesElemPtr = config.FirstChildElement(ELEM_TABLES);
    if (!tablesElemPtr)
      return;

    for (auto tableElemPtr = tablesElemPtr->FirstChildElement(ELEM_TABLE); tableElemPtr;
         tableElemPtr = tableElemPtr->NextSiblingElement(ELEM_TABLE))
    {
      createIndexedTable(*tableElemPtr);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//



  void Controller::createIndexedTable(const tinyxml2::XMLElement& tableConfig)
  {
    constexpr auto ATTR_TABLE_NAME = "Name";
    constexpr auto ATTR_TABLE_INDEX_COLUMN = "IndexColumn";
    constexpr auto ATTR_ADD_MISSING_SYMBOLS = "ExpandSymbolTable";
    constexpr auto ATTR_TABLE_SYMBOLOGY = "Symbology";
    constexpr auto ATTR_DEFAULTS_TABLE = "DefaultsTable";

    try
    {
      std::string name, defaultsTableName, indexesStr;
      Symbology symbology;

      bool haveIndexes = XMLConfig::parseAttribute(tableConfig, ATTR_TABLE_INDEX, indexesStr, std::string());
      if (!haveIndexes)
        return;

      auto indexes = util::splitString(indexesStr, ",", true, false);

      bool createSymbolIndexedTable = false, createVenueIndexedTable = false, createSymbolVenueIndexedTable = false;

      for (auto& index : indexes)
      {
        auto lcIndex = index;

        std::transform(lcIndex.begin(), lcIndex.end(), lcIndex.begin(),
            [](unsigned char c) { return static_cast<unsigned char>(std::tolower(c)); });

        if (lcIndex == ATTRVAL_SYMBOL)
          createSymbolIndexedTable = true;
        else if (lcIndex == ATTRVAL_VENUE)
          createVenueIndexedTable = true;
        else if (lcIndex == ATTRVAL_SYMBOLVENUE)
          createSymbolVenueIndexedTable = true;
        else
          THROW_CONFIG_EX_XML("Unknown index type '" << index << "'.", tableConfig);
      }

      XMLConfig::parseAttribute(tableConfig, ATTR_TABLE_NAME, name);
      bool haveSymbology = XMLConfig::parseAttribute(tableConfig, ATTR_TABLE_SYMBOLOGY, symbology, Symbology());
      bool haveDefaultsTable
          = XMLConfig::parseAttribute(tableConfig, ATTR_DEFAULTS_TABLE, defaultsTableName, std::string());

      auto itr = m_tables.find(name);
      assert(itr != m_tables.end());
      auto& sourceTable = itr->second;

      std::string indexColumnName;
      XMLConfig::parseAttribute(tableConfig, ATTR_TABLE_INDEX_COLUMN, indexColumnName, std::string());

      bool addMissingSymbols;
      XMLConfig::parseAttribute(tableConfig, ATTR_ADD_MISSING_SYMBOLS, addMissingSymbols, true);

      // Set SymConverter
      PassThroughSymConverter passThroughSymConverter;
      const SymConverter* symConverterPtr = &passThroughSymConverter;

      if (haveSymbology)
        symConverterPtr = &getSymConverter(symbology, m_systemSymbology);

      // Defaults
      std::vector<Table::Value> defaultValues;

      if (haveDefaultsTable)
      {
        auto& defaultsTable = getTable(defaultsTableName);

        if (defaultsTable.getRowCount() != 1)
          THROW_CONFIG_EX_XML(
              "Table '" << defaultsTableName << "' must have exactly one row to be used as a table of defaults values.",
              tableConfig);

        defaultsTable.iterate([&](auto& row) { defaultValues = row; });
      }

      if (createSymbolIndexedTable)
      {
        SymbolIndexedTable table(sourceTable, m_symbolTable, addMissingSymbols, defaultValues, indexColumnName,
            *symConverterPtr, m_symbolFilter);
        m_symbolIndexedTables.emplace(name, std::move(table));
      }

      if (createVenueIndexedTable)
      {
        VenueIndexedTable table(sourceTable, m_symbolTable, addMissingSymbols, defaultValues, indexColumnName,
            *symConverterPtr, m_symbolFilter);
        m_venueIndexedTables.emplace(name, std::move(table));
      }

      if (createSymbolVenueIndexedTable)
      {
        SymbolVenueIndexedTable table(sourceTable, m_symbolTable, addMissingSymbols, defaultValues, indexColumnName,
            *symConverterPtr, m_symbolFilter);
        m_symbolVenueIndexedTables.emplace(name, std::move(table));
      }
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX_XML(ex, "Could not create indexed table.", tableConfig);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::createSymbolTable(const tinyxml2::XMLElement& config)
  {
    constexpr auto ELEM_SYMBOL_TABLE = "SymbolTable";
    constexpr auto ATTR_CAPACITY = "Capacity";

    constexpr uint32_t DEFAULT_SYMBOL_CAPACITY = 100;
    constexpr uint32_t DEFAULT_VENUE_CAPACITY = 0;

    auto symbolTableElemPtr = config.FirstChildElement(ELEM_SYMBOL_TABLE);
    XMLConfig::markProcessed(symbolTableElemPtr);

    uint32_t symbolCapacity = DEFAULT_SYMBOL_CAPACITY, venueCapacity = DEFAULT_VENUE_CAPACITY + 1;
    std::vector<Symbol> symbols;
    std::vector<Venue> venues;

    if (symbolTableElemPtr)
    {
      //--------------------------------------------------------------------------------------------------------------//
      // Have SymbolTable config - parse it.
      //--------------------------------------------------------------------------------------------------------------//

      if (auto dupElemPtr = symbolTableElemPtr->NextSiblingElement(ELEM_SYMBOL_TABLE))
      {
        THROW_CONFIG_EX_XML("Duplicate element <" << ELEM_SYMBOL_TABLE << ">.", *dupElemPtr);
      }

      //--------------------------------------------------------------------------------------------------------------//
      // Symbols
      //--------------------------------------------------------------------------------------------------------------//

      auto symbolsElemPtr = symbolTableElemPtr->FirstChildElement("Symbols");
      if (symbolsElemPtr)
      {
        bool hasSymbolCapacity
            = XMLConfig::parseAttribute(*symbolsElemPtr, ATTR_CAPACITY, symbolCapacity, DEFAULT_SYMBOL_CAPACITY);

        symbols = XMLConfig::parseListConfig<Symbol>(*symbolsElemPtr, *this);

        m_symbolFilter.filter(symbols);

        // Validate
        if (hasSymbolCapacity && symbols.size() > symbolCapacity)
        {
          THROW_CONFIG_EX_XML(
              "Specified " << ATTR_CAPACITY << " is less than the number of specified symbols.", *symbolTableElemPtr);
        }

        if (!hasSymbolCapacity)
        {
          if (symbols.empty())
            symbolCapacity = DEFAULT_SYMBOL_CAPACITY;
          else
            symbolCapacity = symbols.size();
        }
      }

      //--------------------------------------------------------------------------------------------------------------//
      // Venues
      //--------------------------------------------------------------------------------------------------------------//

      auto venuesElemPtr = symbolTableElemPtr->FirstChildElement("Venues");
      if (venuesElemPtr)
      {
        bool hasVenueCapacity
            = XMLConfig::parseAttribute(*venuesElemPtr, ATTR_CAPACITY, venueCapacity, DEFAULT_VENUE_CAPACITY);
        venues = XMLConfig::parseListConfig<Venue>(*venuesElemPtr, *this);

        ++venueCapacity; // Empty venue is always there

        // Validate
        if (hasVenueCapacity && (1 + venues.size()) > venueCapacity)
        {
          THROW_CONFIG_EX_XML(
              "Specified " << ATTR_CAPACITY << " is less than the number of specified venues + default empty venue.",
              *symbolTableElemPtr);
        }

        if (!hasVenueCapacity)
        {
          if (venues.empty())
            venueCapacity = DEFAULT_VENUE_CAPACITY + 1;
          else
            venueCapacity = venues.size() + 1;
        }
      }
    }

    //----------------------------------------------------------------------------------------------------------------//
    // Create symbol table and prime.
    //----------------------------------------------------------------------------------------------------------------//

    m_symbolTable = createSymbolTableObject(symbolCapacity, venueCapacity);

    // Add default empty venue if it's a new symbol table
    if (!m_export || m_startupMode == StartupMode::NEW || m_startupMode == StartupMode::FORCE_NEW)
      m_symbolTable.addVenue({});

    for (auto& symbol : symbols)
      m_symbolTable.addSymbol(symbol);

    for (auto& venue : venues)
      m_symbolTable.addVenue(venue);

    LOG4CXX_INFO(m_logger,
        "SymbolTable config:"
        "\n SymbolCapacity: "
            << symbolCapacity << "\n VenueCapacity: " << venueCapacity << "\n Primed: " << symbols.size()
            << " symbol(s), " << venues.size() << " venues");
  }

  //------------------------------------------------------------------------------------------------------------------//

  SymbolTable Controller::createSymbolTableObject(uint32_t symbolCapacity, uint32_t venueCapacity)
  {
    if (m_export)
    {
      switch (m_startupMode)
      {
        case StartupMode::NEW: return SymbolTable(SharedNew(), m_instance, symbolCapacity, venueCapacity, true);
        case StartupMode::RESUME: return SymbolTable(SharedResume(), m_instance, symbolCapacity, venueCapacity);
        case StartupMode::FORCE_NEW: return SymbolTable(SharedNew(), m_instance, symbolCapacity, venueCapacity, false);
        default: THROW_CONFIG_EX("Unknown Startup Mode.");
      }
    }
    else
    {
      return SymbolTable(Local(), symbolCapacity, venueCapacity);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::parseGeneralConfig(const tinyxml2::XMLElement& config)
  {
    constexpr auto ATTR_BULLET_TIME = "BulletTime";
    constexpr auto ATTR_TIME_CONTROLLER = "TimeController";
    constexpr auto ATTR_SYMBOL_RANGE = "SymbolRange";
    constexpr auto ATTR_SYMBOL_RANGE_FILE = "SymbolRangeFile";
    constexpr auto ATTR_PYTHON_PATH = "PythonPath";

    std::string extTimeControllerShmemName;
    SymbolFilter cfgSymbolFilter;
    std::filesystem::path symbolRangeFile;
    uint32_t heartbeatPeriodMs;
    std::string pythonPath;

    XMLConfig::parseAttribute(config, "Symbology", m_systemSymbology, DEFAULT_SYMBOLOGY);
    XMLConfig::parseAttribute(config, "Export", m_export, false);
    XMLConfig::parseAttribute(config, "HeartbeatPeriodMs", heartbeatPeriodMs, uint32_t(1000));
    XMLConfig::parseAttribute(config, ATTR_BULLET_TIME, m_isBulletTimeMode, false);
    XMLConfig::parseAttribute(config, ATTR_TIME_CONTROLLER, extTimeControllerShmemName, std::string());
    XMLConfig::parseAttribute(config, ATTR_PYTHON_PATH, pythonPath, std::string());

    bool haveSymbolRange = XMLConfig::parseAttribute(config, ATTR_SYMBOL_RANGE, cfgSymbolFilter, {});
    bool haveSymbolRangeFile = XMLConfig::parseFormatAttribute(
        config, ATTR_SYMBOL_RANGE_FILE, symbolRangeFile, std::filesystem::path(), getFormatMap());

    if (m_symbolFilter.isLimiting() && (haveSymbolRange || haveSymbolRangeFile))
      THROW_CONFIG_EX_XML(ATTR_SYMBOL_RANGE << " is already specified.", config);

    if (haveSymbolRange && haveSymbolRangeFile)
    {
      THROW_CONFIG_EX_XML(
          "Cannot specify both " << ATTR_SYMBOL_RANGE << " and " << ATTR_SYMBOL_RANGE_FILE << '.', config);
    }

    try
    {
      if (haveSymbolRange)
        m_symbolFilter = cfgSymbolFilter;
      if (haveSymbolRangeFile)
        m_symbolFilter = SymbolFilter::fromFile(symbolRangeFile);
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX_XML(ex, "Invalid symbol range.", config);
    }

    m_heartbeatPeriod = std::chrono::milliseconds(heartbeatPeriodMs);

    if (!extTimeControllerShmemName.empty() && !m_isBulletTimeMode)
    {
      THROW_CONFIG_EX_XML("Attribute " << ATTR_TIME_CONTROLLER << " can only be specified when attribute "
                                       << ATTR_BULLET_TIME << " is set to 'true'.",
          config);
    }

    if (!extTimeControllerShmemName.empty())
      openExternalTimeController(extTimeControllerShmemName);

    // Parse and resolve python paths
    auto pythonPaths = util::splitString(pythonPath, ":", false, false);
    m_pythonPaths.reserve(pythonPaths.size());
    for (auto& pp : pythonPaths)
      m_pythonPaths.push_back(XMLConfig::resolve(pp, &config).string());

    LOG4CXX_INFO(m_logger,
        "Config:"
        "\n  BulletTime: "
            << m_isBulletTimeMode << "\n  Symbology: " << m_systemSymbology << "\n  SymbolRange: "
            << m_symbolFilter.getRangeString() << "\n  Export: " << (m_export ? "YES" : "NO") << "\n  ExportBookLVC: "
            << "\n  HeartbeatPeriod: " << m_heartbeatPeriod.count() << "ms"
            << "\n  ExtTimeController: " << extTimeControllerShmemName);
  }

  //------------------------------------------------------------------------------------------------------------------//


  void Controller::parsePriceBookConfig(const tinyxml2::XMLElement& config)
  {
    constexpr auto ELEM_PRICE_BOOK = "PriceBook";
    constexpr auto ATTR_TRACK_LEVELS = "TrackLevels";
    constexpr auto ATTR_EXPORT = "Export";

    constexpr uint32_t DEFAULT_BOOK_LVC_DEPTH = 5;

    auto bookElemPtr = config.FirstChildElement(ELEM_PRICE_BOOK);
    XMLConfig::markProcessed(bookElemPtr);

    if (bookElemPtr)
    {
      m_havePriceBooks = true;

      XMLConfig::parseAttribute(*bookElemPtr, ATTR_TRACK_LEVELS, m_priceBookTrackLevels, DEFAULT_BOOK_LVC_DEPTH);
      XMLConfig::parseAttribute(*bookElemPtr, ATTR_EXPORT, m_exportPriceBookLvc, m_export);

      if (m_priceBookTrackLevels == 0)
        THROW_CONFIG_EX_XML(ATTR_TRACK_LEVELS << " must be greater than zero.", *bookElemPtr);

      createPriceBooks();
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  // void Controller::parseTradingConfig()
  // {
  //   auto tradingConfigPtr = m_configPtr->FirstChildElement("Trading");
  //   XMLConfig::markProcessed(tradingConfigPtr);

  //   if (tradingConfigPtr)
  //   {
  //     XMLConfig::parseAttribute(*tradingConfigPtr, "APIHost", trackLevels, "");
  //     XMLConfig::parseAttribute(*tradingConfigPtr, "APIPort", indexSize, "");
  //     XMLConfig::parseAttribute()
  //     createConsPriceBooks(trackLevels, indexSize);
  //     m_api = std::make_unique<binapi::rest::api>(m_ioctx, m_host ,m_port,std::move(m_apiKey), std::move(m_secret) ,10000); // recvWindow
  //   }
  // }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::parseCachesConfig(const tinyxml2::XMLElement& config)
  {
    try
    {
      auto sigCachePtr = std::make_unique<SigCacheNode>(*this, config);
      m_sigCachePtr = sigCachePtr.get();

      m_nodes.push_back(std::move(sigCachePtr));
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX_XML(ex, "Error creating cache.", config);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  const Node& Controller::addNode(std::unique_ptr<Node>&& node)
  {
    assert(m_phase == Phase::INIT);
    return *m_nodes.emplace_back(std::move(node));
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::start()
  {
    assert(m_phase == Phase::INIT);

    try
    {
      callSignalRegCallbacks();

      m_phase = Phase::POST_INIT;

      wireSubscriptions();
      checkCacheRequests();

      for (auto& nodePtr : m_nodes)
      {
        LOG4CXX_INFO(m_logger, "Post-initializing '" << nodePtr->getName() << "'...");
        try
        {
          nodePtr->postInitialize();
        }
        catch (const std::exception& ex)
        {
          RETHROW_EX(ex, RuntimeException, "Error post-initializing '" << nodePtr->getName() << "'.");
        }
      }

      logSignalInfos();

      createShmemInstanceInfo();

      if (!m_isBulletTimeMode)
        reserveArenas();

      m_phase = Phase::RUNNING;

      for (auto& nodePtr : m_nodes)
      {
        LOG4CXX_INFO(m_logger, "Starting RX [" << nodePtr->getName() << "]...");

        try
        {
          nodePtr->startRx();
        }
        catch (const std::exception& ex)
        {
          RETHROW_EX(ex, RuntimeException, "Error starting RX '" << nodePtr->getName() << "'.");
        }
      }

      for (auto& nodePtr : m_nodes)
      {
        LOG4CXX_INFO(m_logger, "Starting TX [" << nodePtr->getName() << "]...");

        try
        {
          nodePtr->startTx();
        }
        catch (const std::exception& ex)
        {
          RETHROW_EX(ex, RuntimeException, "Error starting TX '" << nodePtr->getName() << "'.");
        }
      }

#if 0
      if (m_isBulletTimeMode)
        startSigStreamMonitoring();
#endif

      LOG4CXX_INFO(m_logger, "==================== RUNNING ====================");
    }
    catch (const std::exception& ex)
    {
      LOG4CXX_FATAL(m_logger, STACK_MSG("Startup failed", ex.what()));
      stop();
      RETHROW_EX(ex, RuntimeException, "Startup failed.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//


  void Controller::stop() noexcept
  {
    switch (m_phase)
    {
      case Phase::POST_INIT:
      case Phase::RUNNING: break;
      default: return;
    }

    try
    {
#if 0
      // Stop bullet time monitoring
      if (m_isBulletTimeMode)
        stopSigStreamMonitoring();
#endif

      m_phase = Phase::STOP;

      if (m_shmemInstanceInfo.isInitialized())
        m_shmemInstanceInfo.preStopHeartbeat();

      LOG4CXX_INFO(m_logger, "Stopping nodes...");

      // Stopping TX
      for (auto& nodePtr : m_nodes)
      {
        LOG4CXX_INFO(m_logger, "Pre-stopping TX [" << nodePtr->getName() << "]...");
        try
        {
          nodePtr->preStopTx();
        }
        catch (const std::exception& ex)
        {
          LOG4CXX_ERROR(m_logger, "Error pre-stopping TX [" << nodePtr->getName() << "]: " << ex.what());
        }
      }

      if (m_isBulletTimeMode)
        releaseAllSigStreams();

      for (auto& nodePtr : m_nodes)
      {
        LOG4CXX_INFO(m_logger, "Stopping TX [" << nodePtr->getName() << "]...");
        try
        {
          nodePtr->stopTx();
        }
        catch (const std::exception& ex)
        {
          LOG4CXX_ERROR(m_logger, "Error stopping TX [" << nodePtr->getName() << "]: " << ex.what());
        }
      }

      // Stopping RX
      for (auto& nodePtr : m_nodes)
      {
        LOG4CXX_INFO(m_logger, "Pre-stopping RX [" << nodePtr->getName() << "]...");
        try
        {
          nodePtr->preStopRx();
        }
        catch (const std::exception& ex)
        {
          LOG4CXX_ERROR(m_logger, "Error pre-stopping RX [" << nodePtr->getName() << "]: " << ex.what());
        }
      }

      for (auto& nodePtr : m_nodes)
      {
        LOG4CXX_INFO(m_logger, "Stopping RX [" << nodePtr->getName() << "]...");
        try
        {
          nodePtr->stopRx();
        }
        catch (const std::exception& ex)
        {
          LOG4CXX_ERROR(m_logger, "Error stopping RX [" << nodePtr->getName() << "]: " << ex.what());
        }
      }

      if (m_shmemInstanceInfo.isInitialized())
        m_shmemInstanceInfo.stopHeartbeat();

      m_phase = Phase::FINALIZED;
    }
    catch (const std::exception& ex)
    {
      LOG4CXX_ERROR(m_logger, "Stopping failed: " << ex.what());
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::startSigStreamMonitoring()
  {
    m_monitoringThread = std::thread(&Controller::sigStreamMonitoringLoop, this);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::stopSigStreamMonitoring()
  {
    m_monitoringCv.notify_one();
    if (m_monitoringThread.joinable())
      m_monitoringThread.join();
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::releaseAllSigStreams()
  {
    for (auto& ssInfoPtr : m_sigStreams)
    {
      ssInfoPtr->m_running = true;
      asm volatile("" ::: "memory"); // NOLINT(hicpp-no-assembler)
      ssInfoPtr->m_cv.notify_one();
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::subscribe(const Node* requestor, const SigType& sigType,
      const std::variant<SigName, std::regex>& sigName, SymbolIndex symbolIndex, VenueIndex venueIndex,
      const SignalCallback& signalCallback, const BadSignalCallback& badSignalCallback)
  {
    assert(!sigName.valueless_by_exception());

    if (m_phase != Phase::INIT)
      throw RuntimeException("Can only subscribe in INIT phase.");

    m_subscriptions.emplace_back(sigName, sigType, symbolIndex, venueIndex, signalCallback, badSignalCallback,
        requestor ? requestor : &EMPTY_NODE);
  }

  //------------------------------------------------------------------------------------------------------------------//

  PubHandle<SigHeader> Controller::registerSignal(const Node* requestor, const SigType& sigType, const SigName& sigName,
      const SigDims& maxSigDims, SymbolVenueIndex)
  {
    auto nodePtr = requestor ? requestor : &EMPTY_NODE;

    assert(sigName);
    assert(sigType);

    if (m_phase != Phase::INIT)
      throw RuntimeException("Can only register output signal in INIT phase.");

    auto& sigInfoPtr = m_sigInfoMap[sigName];

    if (sigInfoPtr)
    {
      // This signal is already registered

      if (sigInfoPtr->sigTypeInfo->sigType != sigType)
      {
        THROW_CONFIG_EX("Node '" << nodePtr->getName() << "' is attempting to register output signal '" << sigName
                                 << "' with type " << sigType
                                 << "; however, this signal has already been registered with type "
                                 << sigInfoPtr->sigTypeInfo->sigType << " by node '" << sigInfoPtr->nodeOutput[0]
                                 << "' and possibly other nodes.");
      }

      if (sigInfoPtr->sigDims != maxSigDims)
      {
        THROW_CONFIG_EX("Node '" << nodePtr->getName() << "' is attempting to register output signal '" << sigName
                                 << "' with dimensions [" << util::joinStrings(maxSigDims)
                                 << "]; however, this signal has already been registered with dimensions ["
                                 << util::joinStrings(sigInfoPtr->sigDims) << "] by node '" << sigInfoPtr->nodeOutput[0]
                                 << "' and possibly other nodes.");
      }
    }
    else
    {
      auto sigTypeInfoPtr = getRegistry().getSigTypeInfo(sigType);

      if (!sigTypeInfoPtr)
      {
        THROW_CONFIG_EX("Attempting to register signal '" << sigName << "' with unknown type '" << sigType << "'.");
      }

      if (maxSigDims.size() != sigTypeInfoPtr->dimCount)
      {
        THROW_CONFIG_EX("Wrong number of dimensions supplied (actual: " << maxSigDims.size() << ", expected: "
                                                                        << sigTypeInfoPtr->dimCount << ").");
      }

      auto sigSize = sigTypeInfoPtr->sigSizer(maxSigDims);

      m_sigInfos.emplace_back(
          std::make_unique<FullSigInfo>(m_symbolTable, sigName, sigTypeInfoPtr, maxSigDims, sigSize));
      sigInfoPtr = m_sigInfos.back().get();

      if (m_isBulletTimeMode)
      {
        auto& dispatcher = sigInfoPtr->dispatcher;

        dispatcher.setBulletTimeCallback(
            [&, this](const SigName& sigName, SymbolVenueIndex argSymbolVenueIndex,
                std::variant<const SigPtr*, NanoTimestamp> sigOrTime, SigStreamHandle sigStreamHandle) {
              this->publishBulletTime(sigName, argSymbolVenueIndex, sigOrTime, sigStreamHandle, dispatcher);
            });
      }
    }

    if (std::find(sigInfoPtr->nodeOutput.begin(), sigInfoPtr->nodeOutput.end(), nodePtr)
        == sigInfoPtr->nodeOutput.end())
      sigInfoPtr->nodeOutput.push_back(nodePtr);

    /*if (!symbolIndex.ok())
      sigInfoPtr->allSymbols = true;
    else
      sigInfoPtr->symbolIndices.push_back(symbolIndex);

    auto& dispatcherPtr = sigInfoPtr->dispatchers[symbolIndex];

    if (!dispatcherPtr)
    {
      dispatcherPtr = std::make_unique<Dispatcher>(m_symbolTable, sigName);
      if (m_isBulletTimeMode)
      {
        dispatcherPtr->setBulletTimeCallback([&, this](const SigName& sigName, SymbolVenueIndex symbolIndex,
                                              std::variant<const SigPtr*, NanoTimestamp> sigOrTime,
                                              SigStreamHandle sigStreamHandle) {
          const Dispatcher& dispatcher = *dispatcherPtr;
          this->publishBulletTime(sigName, symbolIndex, sigOrTime, sigStreamHandle, dispatcher);
        });
      }
    }*/

    return PubHandle<SigHeader>(sigInfoPtr->dispatcher);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::terminate()
  {
    //m_running = false; // I set this to false here to avoid race conditions
    //g_runMutex.unlock();
    LOG4CXX_INFO(m_logger, "Terminating.");
    m_stopFunc();
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::publishBulletTime(const SigName& sigName, SymbolVenueIndex symbolVenueIndex,
      std::variant<const SigPtr*, NanoTimestamp> sigOrTime, SigStreamHandle sigStreamHandle,
      const Dispatcher& dispatcher) noexcept
  {
    auto& sigStreamInfo = *reinterpret_cast<SigStreamInfo*>(sigStreamHandle); // NOLINT

    if (_unlikely(m_phase != Phase::RUNNING))
    {
      if (sigStreamInfo.m_lock)
        sigStreamInfo.m_lock.unlock();
      return;
    }

    m_monitoringCv.notify_one();

    if (_unlikely(!sigStreamInfo.m_lock))
      sigStreamInfo.m_lock.lock();

    if (_unlikely(sigStreamInfo.m_finished))
    {
      if (!sigStreamInfo.m_errorShown)
      {
        LOG4CXX_ERROR(m_logger, "SigStream '" << sigStreamInfo.m_name << "' published after end-of-stream - ignoring.");
        sigStreamInfo.m_errorShown = true;
      }

      return;
    }

    if (_unlikely(sigStreamInfo.m_hasSavedSig))
    {
      LOG4CXX_ERROR(m_logger, "SigStream '" << sigStreamInfo.m_name << "' published while paused - ignoring.");
      return;
    }

    //----------------------------------------------------------------------------------------------------------------//
    // Save signal
    //----------------------------------------------------------------------------------------------------------------//

    if (auto sigPtrPtrPtr = std::get_if<const SigPtr*>(&sigOrTime))
    {
      sigStreamInfo.m_savedSig = **sigPtrPtrPtr;
      sigStreamInfo.m_savedSigTimestamp = sigStreamInfo.m_savedSig->time; // %= NANOS_IN_DAY;
    }
    else
    {
      sigStreamInfo.m_savedSig.reset();
      sigStreamInfo.m_savedSigTimestamp = std::get<NanoTimestamp>(sigOrTime); // %= NANOS_IN_DAY;
    }
    sigStreamInfo.m_savedSigName = sigName;
    sigStreamInfo.m_savedSigSymbolVenueIndex = symbolVenueIndex;
    sigStreamInfo.m_savedSigDisp = &dispatcher;
    sigStreamInfo.m_hasSavedSig = true;

    auto oldestSigStreamPtr = advanceBulletTime(&sigStreamInfo);

    if (m_phase == Phase::RUNNING && oldestSigStreamPtr != &sigStreamInfo)
    {
      sigStreamInfo.m_running = false;
      sigStreamInfo.m_cv.wait(sigStreamInfo.m_lock, [&sigStreamInfo]() { return sigStreamInfo.m_running; });
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::closeSigStream(SigStreamHandle handle)
  {
    auto& sigStreamInfo = *reinterpret_cast<SigStreamInfo*>(handle); // NOLINT

    if (_unlikely(m_phase != Phase::RUNNING))
    {
      if (sigStreamInfo.m_lock)
        sigStreamInfo.m_lock.unlock();
      return;
    }

    m_monitoringCv.notify_one();

    if (_unlikely(!sigStreamInfo.m_lock))
      sigStreamInfo.m_lock.lock();

    sigStreamInfo.m_finished = true;

    LOG4CXX_INFO(m_logger, "SigStream '" << sigStreamInfo.m_name << "' finished.");

    advanceBulletTime(nullptr);

    sigStreamInfo.m_lock.unlock();
  }

  //------------------------------------------------------------------------------------------------------------------//

  Controller::SigStreamInfo* Controller::advanceBulletTime(Controller::SigStreamInfo* curSigStreamPtr)
  {
    //----------------------------------------------------------------------------------------------------------------//
    // Find the oldest saved signal.
    //----------------------------------------------------------------------------------------------------------------//

    SigStreamInfo* oldestSigPtr = nullptr;

    for (auto& sigStreamInfoPtr : m_sigStreams)
    {
      SigStreamInfo& s = *sigStreamInfoPtr;

      if (!s.m_finished)
      {
        if (!s.m_hasSavedSig)
        {
          // This SigStream hasn't published any signals yet. Need to wait until all SigStreams publish theit signals.
          return nullptr;
        }

        if (!oldestSigPtr || oldestSigPtr->m_savedSigTimestamp > s.m_savedSigTimestamp)
          oldestSigPtr = &s;
      }
    }

    // Possible values of oldestSigPtr:
    //  * oldestSigPtr != nullptr - oldestSigPtr points to the next stream to run
    //  * oldestSigPtr == nullptr - all streams are finished

    if (m_extTimeControllerPtr)
    {
      if (!oldestSigPtr)
      {
        // All done
        m_extTimeControllerPtr->nextWakeupTime = -1;
        m_extTimeControllerPtr->cycleProcessed = m_extTimeControllerPtr->cycleToProcess;
      }
      else
      {
        while (m_phase == Phase::RUNNING
            && (m_extTimeControllerPtr->timeToProcess < 0
                || oldestSigPtr->m_savedSig->time.time_since_epoch().count()
                    > m_extTimeControllerPtr->timeToProcess % NANOS_IN_DAY))
        {
          m_extTimeControllerPtr->nextWakeupTime = oldestSigPtr->m_savedSig->time.time_since_epoch().count();
          int64_t cycleToProcess = m_extTimeControllerPtr->cycleToProcess;
          m_extTimeControllerPtr->cycleProcessed = cycleToProcess;

          while (m_phase == Phase::RUNNING && m_extTimeControllerPtr->cycleToProcess == cycleToProcess)
            std::this_thread::yield();
        }
      }
    }

    if (!oldestSigPtr)
    {
      // All streams are finished.
      terminate();
      return nullptr;
    }

    if (m_phase == Phase::RUNNING)
    {
      m_clockPtr->setBulletTime(oldestSigPtr->m_savedSigTimestamp);

      oldestSigPtr->m_hasSavedSig = false;

      if (oldestSigPtr->m_savedSig)
      {
        auto savedSig = oldestSigPtr->m_savedSig;
        oldestSigPtr->m_savedSig.reset();
        oldestSigPtr->m_savedSigDisp->dispatch(oldestSigPtr->m_savedSigSymbolVenueIndex, savedSig);
      }
      else
      {
        oldestSigPtr->m_savedSigDisp->dispatchBad(
            oldestSigPtr->m_savedSigSymbolVenueIndex, oldestSigPtr->m_savedSigTimestamp);
      }

      if (oldestSigPtr != curSigStreamPtr)
      {
        oldestSigPtr->m_running = true;
        asm volatile("" ::: "memory"); // NOLINT(hicpp-no-assembler)
        oldestSigPtr->m_cv.notify_one();
      }

      return oldestSigPtr;
    }
    else
    {
      return nullptr;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::sigStreamMonitoringLoop()
  {
    LOG4CXX_INFO(m_logger, "Started SigStream monitoring.");

    std::unique_lock<std::mutex> lock(m_streamMutex);

    while (m_phase == Phase::RUNNING)
    {
      auto res = m_monitoringCv.wait_for(lock, std::chrono::seconds(5));

      if (m_phase != Phase::RUNNING)
        break;

      if (res == std::cv_status::timeout)
      {
        std::vector<std::string> names;

        for (auto& ssInfoPtr : m_sigStreams)
        {
          if (!ssInfoPtr->m_finished && !ssInfoPtr->m_savedSig)
            names.push_back(ssInfoPtr->m_name);
        }

        LOG4CXX_FATAL(m_logger, "SigStreams " << util::joinStrings(names) << " seem to be stuck. Terminating.");

        terminate();
      }
    }

    LOG4CXX_INFO(m_logger, "SigStream monitoring finished.");
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigStreamHandle Controller::registerSigStream(const std::string_view& name)
  {
    if (m_isBulletTimeMode)
    {
      m_sigStreams.emplace_back(std::make_unique<SigStreamInfo>(std::string(name), m_streamMutex));
      LOG4CXX_INFO(m_logger, "Registered SigStream '" << name << "'.");
      return m_sigStreams.back().get();
    }
    else
      return nullptr;
  }

  //------------------------------------------------------------------------------------------------------------------//

  const SigInfo* Controller::getSigInfo(const SigName& sigName)
  {
    //assert(m_phase > Phase::INIT);

    auto itr = m_sigInfoMap.find(sigName);

    if (itr != m_sigInfoMap.end())
      return itr->second;
    else
      return nullptr;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::logSignalInfos()
  {
    std::stringstream ss;

    for (const auto& sigInfoPtr : m_sigInfos)
    {
      ss << sigInfoPtr->sigName << "\n  Type: " << sigInfoPtr->sigTypeInfo->sigType << "\n  Dimensions: ["
         << util::joinStrings(sigInfoPtr->sigDims) << ']'
         << "\n  AllSymbol: " << (sigInfoPtr->allSymbols ? "yes" : "no") << "\n  Subscribed by: "
         << util::joinStrings(sigInfoPtr->nodeInput, ", ", [](auto* c) { return c->getName(); }) << "\n  Published by: "
         << util::joinStrings(sigInfoPtr->nodeOutput, ", ", [](auto* c) { return c->getName(); }) << '\n';
    }

    LOG4CXX_INFO(m_logger, "Signals:\n" << ss.str());
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::vector<SigName> Controller::getPublishedSignals() const
  {
    std::vector<SigName> sigNames;

    std::for_each(m_sigInfos.begin(), m_sigInfos.end(), [&](auto& sigInfoPtr) {
      if (!sigInfoPtr->nodeOutput.empty())
        sigNames.push_back(sigInfoPtr->sigName);
    });

    return sigNames;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::vector<SigName> Controller::getSubscribedSignals(const Node& node) const
  {
    std::vector<SigName> sigNames;

    std::for_each(m_sigInfos.begin(), m_sigInfos.end(), [&](auto& sigInfoPtr) {
      if (std::find(sigInfoPtr->nodeInput.begin(), sigInfoPtr->nodeInput.end(), &node) != sigInfoPtr->nodeInput.end())
        sigNames.push_back(sigInfoPtr->sigName);
    });

    return sigNames;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::openExternalTimeController(const std::string& shmemName)
  {
    try
    {
      boost::interprocess::shared_memory_object shm(
          boost::interprocess::open_only, shmemName.c_str(), boost::interprocess::read_write);

      m_extTimeControllerShmemRegion = boost::interprocess::mapped_region(shm, boost::interprocess::read_write);
      // NOLINTNEXTLINE
      m_extTimeControllerPtr = reinterpret_cast<ExtTimeController*>(m_extTimeControllerShmemRegion.get_address());

      if (m_extTimeControllerPtr->cycleToProcess != -1 || m_extTimeControllerPtr->timeToProcess != -1)
        THROW_CONFIG_EX("External Time Manager shmem is not in initial state.");
    }
    catch (const boost::interprocess::interprocess_exception& ex)
    {
      THROW_CONFIG_EX("Could not open Time Controller shmem '" << shmemName << "' [" << ex.what() << "].");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::wireSubscriptions()
  {
    for (const auto& sub : m_subscriptions)
    {
      auto sigNamePtr = std::get_if<SigName>(&std::get<0>(sub));
      auto sigNameRegexPtr = std::get_if<std::regex>(&std::get<0>(sub));
      auto& subSigType = std::get<SigType>(sub);
      auto subSymbolIndex = std::get<SymbolIndex>(sub);
      auto subVenueIndex = std::get<VenueIndex>(sub);
      auto& sigCallback = std::get<SignalCallback>(sub);
      auto& badSigCallback = std::get<BadSignalCallback>(sub);
      auto subNodePtr = std::get<const Node*>(sub);

      if (sigNamePtr && *sigNamePtr)
      {
        //------------------------------------------------------------------------------------------------------------//
        // Signal name specified
        //------------------------------------------------------------------------------------------------------------//

        auto sigInfoItr = m_sigInfoMap.find(*sigNamePtr);

        if (sigInfoItr != m_sigInfoMap.end())
        {
          auto sigInfoPtr = sigInfoItr->second;

          if (subSigType && subSigType != sigInfoPtr->sigTypeInfo->sigType)
          {
            THROW_CONFIG_EX("Node '" << subNodePtr->getName() << "' tries to subscribe to signal '" << *sigNamePtr
                                     << "' with type " << subSigType << "; however, this signal is published with type "
                                     << sigInfoPtr->sigTypeInfo->sigType << " by node '" << sigInfoPtr->nodeOutput[0]
                                     << "' and possibly other nodes.");
          }

          if (sigCallback)
          {
            sigInfoPtr->dispatcher.addCallback(subSymbolIndex, subVenueIndex, sigCallback, *subNodePtr);
            sigInfoPtr->nodeInput.push_back(subNodePtr);
          }

          if (badSigCallback)
            sigInfoPtr->dispatcher.addCallback(subSymbolIndex, subVenueIndex, badSigCallback, *subNodePtr);
        }
      }
      else
      {
        //------------------------------------------------------------------------------------------------------------//
        // Signal name NOT specified - subscribe for all signals (matching regex if specifie---//
        // Signal name NOT specified - subscribe for all signals (matching regex if specified)
        //------------------------------------------------------------------------------------------------------------//

        // TODO: add callback only to those dispatchers that match by symbolIndex/venueIndex
        std::for_each(m_sigInfos.begin(), m_sigInfos.end(), [&](auto& sigInfoPtr) {
          if ((!subSigType || subSigType == sigInfoPtr->sigTypeInfo->sigType)
              && (!sigNameRegexPtr || std::regex_match(sigInfoPtr->sigName.str, *sigNameRegexPtr)))
          {
            if (sigCallback)
            {
              sigInfoPtr->dispatcher.addCallback(subSymbolIndex, subVenueIndex, sigCallback, *subNodePtr);
              sigInfoPtr->nodeInput.push_back(subNodePtr);
            }

            if (badSigCallback)
              sigInfoPtr->dispatcher.addCallback(subSymbolIndex, subVenueIndex, badSigCallback, *subNodePtr);
          }
        });
      }
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::createPriceBooks()
  {
    auto capacity = m_symbolTable.getSymbolVenueCapacity();

    if (m_exportPriceBookLvc)
    {
      switch (m_startupMode)
      {
        case StartupMode::NEW:
          m_priceBookLvc = PriceBookLVC(SharedNew(), m_instance, capacity, m_priceBookTrackLevels, true);
          break;
        case StartupMode::FORCE_NEW:
          m_priceBookLvc = PriceBookLVC(SharedNew(), m_instance, capacity, m_priceBookTrackLevels, false);
          break;
        case StartupMode::RESUME:
          m_priceBookLvc = PriceBookLVC(SharedResume(), m_instance, capacity, m_priceBookTrackLevels);
          break;
        default: assert(false);
      }
    }
    else
    {
      m_priceBookLvc = PriceBookLVC(Local(), capacity, m_priceBookTrackLevels);
    }

    // Create PriceBook's
    m_priceBooks.reserve(capacity);

    for (decltype(capacity) i = 0; i < capacity; i++)
    {
      auto [exchTime, tradingState, bidSizeLvc, bidTopBookLvc, askSizeLvc, askTopBookLvc]
          = m_priceBookLvc.getBookMem(i);

      m_priceBooks.emplace_back(exchTime, tradingState, bidSizeLvc, bidTopBookLvc, askSizeLvc, askTopBookLvc,
          m_priceBookLvc.getLwm(), m_priceBookLvc.getWriteHandle(i), m_plNodeAllocatorMgr.getAllocator());
    }

    m_priceBookGivenForWriting.resize(capacity, false);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::createConsPriceBooks(BookSize trackLevels, BookSize indexSize)
  {
    auto symbolCapacity = m_symbolTable.getSymbolCapacity();

    m_consPriceBooks.reserve(symbolCapacity);

    for (decltype(symbolCapacity) i = 0; i < symbolCapacity; i++)
      m_consPriceBooks.emplace_back(trackLevels, m_plConsNodeAllocatorMgr.getAllocator(), indexSize);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::createShmemInstanceInfo()
  {
    if (m_export)
    {
      switch (m_startupMode)
      {
        case StartupMode::NEW:
          m_shmemInstanceInfo = ShmemInstanceInfo(SharedNew(), m_instance,
              std::chrono::duration_cast<std::chrono::minutes>(m_outputTimeShift), m_heartbeatPeriod, true);
          break;

        case StartupMode::FORCE_NEW:
          m_shmemInstanceInfo = ShmemInstanceInfo(SharedNew(), m_instance,
              std::chrono::duration_cast<std::chrono::minutes>(m_outputTimeShift), m_heartbeatPeriod, false);
          break;

        case StartupMode::RESUME:
          m_shmemInstanceInfo = ShmemInstanceInfo(SharedResume(), m_instance,
              std::chrono::duration_cast<std::chrono::minutes>(m_outputTimeShift), m_heartbeatPeriod);
          break;

        default: assert(0);
      }

      m_shmemInstanceInfo.startHeartbeat();
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigCache<SigHeader> Controller::getSigCache(const Node* requestor, const SigType& sigType, const SigName& sigName)
  {
    if (m_phase > Phase::INIT)
    {
      auto& sigCache = m_sigCachePtr->getSigCache(sigName);

      if (sigType)
      {
        auto itr = m_sigInfoMap.find(sigName);

        if (itr != m_sigInfoMap.end())
        {
          if (itr->second->sigTypeInfo->sigType != sigType)
          {
            std::stringstream ss;
            ss << "Cached signal '" << sigName << "' is not of expected type " << sigType << '.';
            throw ConfigException(ss.str());
          }
        }
      }

      return SigCache<SigHeader>(sigCache);
    }
    else
    {
      const auto nodePtr = requestor ? requestor : &EMPTY_NODE;

      if (sigType)
        m_cacheRequests.emplace_back(sigName, sigType, nodePtr);
      return SigCache<SigHeader>(m_sigCachePtr->getSigCache(sigName));
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  const Table& Controller::getTable(const std::string_view& name) const
  {
    auto itr = m_tables.find(std::string(name.data(), name.size()));

    if (itr != m_tables.end())
      return itr->second;
    else
      THROW_CONFIG_EX("Table '" << name << "' is not configured.");
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TTableType>
  const TTableType& Controller::getIndexedTable(
      const std::string_view& name, const std::unordered_map<std::string, TTableType>& tables) const
  {
    std::string nameStr(std::string(name.data(), name.size()));

    auto itr = tables.find(nameStr);

    if (itr != tables.end())
      return itr->second;
    else
    {
      std::string indexName;

      if constexpr (std::is_same_v<TTableType, SymbolIndexedTable>)
        indexName = ATTRVAL_SYMBOL;
      else if constexpr (std::is_same_v<TTableType, VenueIndexedTable>)
        indexName = ATTRVAL_VENUE;
      else if constexpr (std::is_same_v<TTableType, SymbolVenueIndexedTable>)
        indexName = ATTRVAL_SYMBOLVENUE;
      else
        static_assert(util::ALWAYS_FALSE_V<TTableType>);

      bool haveNonIndexedTable = (m_tables.find(nameStr) != m_tables.end());

      if (haveNonIndexedTable)
      {
        THROW_CONFIG_EX("Table '" << name << "' is not indexed. Add attribute " << ATTR_TABLE_INDEX << "='" << indexName
                                  << "' to index the table.");
      }
      else
      {
        THROW_CONFIG_EX("Indexed table '" << name << "' is not configured.");
      }
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  const SymbolIndexedTable& Controller::getSymbolIndexedTable(const std::string_view& name) const
  {
    return getIndexedTable(name, m_symbolIndexedTables);
  }

  //------------------------------------------------------------------------------------------------------------------//


  const VenueIndexedTable& Controller::getVenueIndexedTable(const std::string_view& name) const
  {
    return getIndexedTable(name, m_venueIndexedTables);
  }

  //------------------------------------------------------------------------------------------------------------------//

  const SymbolVenueIndexedTable& Controller::getSymbolVenueIndexedTable(const std::string_view& name) const
  {
    return getIndexedTable(name, m_symbolVenueIndexedTables);
  }

  //------------------------------------------------------------------------------------------------------------------//

 

  template <typename TTableType>
  bool Controller::isTableIndexed(
      const std::string_view& name, const std::unordered_map<std::string, TTableType>& tables) const
  {
    std::string nameStr(name);

    return tables.find(nameStr) != tables.end();
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool Controller::isTableIndexed(const std::string_view& name, SymbolKeyID indexKey) const
  {
    switch (indexKey)
    {
      case SymbolKeyID::SYMBOL: return isTableIndexed(name, m_symbolIndexedTables);
      case SymbolKeyID::VENUE: return isTableIndexed(name, m_venueIndexedTables);
      case SymbolKeyID::SYMBOL_VENUE: return isTableIndexed(name, m_symbolVenueIndexedTables);
      default: return false;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::checkCacheRequests()
  {
    for (auto& cacheRequest : m_cacheRequests)
    {
      auto& sigName = std::get<SigName>(cacheRequest);
      auto& sigType = std::get<SigType>(cacheRequest);
      auto& nodePtr = std::get<const Node*>(cacheRequest);

      auto itr = m_sigInfoMap.find(sigName);

      if (itr != m_sigInfoMap.end())
      {
        auto sigInfoPtr = itr->second;

        if (sigInfoPtr->sigTypeInfo->sigType != sigType)
        {
          THROW_CONFIG_EX("Node '" << nodePtr->getName() << "' requested cache for signal '" << sigName << "' of type "
                                   << sigType << "; however, this signal is published with type "
                                   << sigInfoPtr->sigTypeInfo->sigType << " by node '" << sigInfoPtr->nodeOutput[0]
                                   << "' and possibly other nodes.");
        }
      }

      m_sigCachePtr->getSigCache(sigName);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::createSymConverters(const tinyxml2::XMLElement& config)
  {
    constexpr auto ELEM_SYM_CONVERTERS = "SymConverters";
    constexpr auto ELEM_SYM_CONVERTER = "SymConverter";

    auto symConvsElemPtr = config.FirstChildElement(ELEM_SYM_CONVERTERS);
    if (!symConvsElemPtr)
      return;

    if (auto dupElemPtr = symConvsElemPtr->NextSiblingElement(ELEM_SYM_CONVERTERS))
    {
      THROW_CONFIG_EX_XML("Duplicate element " << ELEM_SYM_CONVERTERS << '.', *dupElemPtr);
    }

    XMLConfig::markProcessed(symConvsElemPtr);

    for (auto symConvElemPtr = symConvsElemPtr->FirstChildElement(ELEM_SYM_CONVERTER); symConvElemPtr;
         symConvElemPtr = symConvElemPtr->NextSiblingElement(ELEM_SYM_CONVERTER))
    {
      XMLConfig::markProcessed(symConvElemPtr);

      Symbology from, to;
      XMLConfig::parseAttribute(*symConvElemPtr, "From", from);
      XMLConfig::parseAttribute(*symConvElemPtr, "To", to);

      if (m_symConverters.find(std::make_tuple(from, to)) != m_symConverters.end())
      {
        THROW_CONFIG_EX_XML(
            "Duplicate configuration for symbology convertion " << from << "->" << to << '.', *symConvElemPtr);
      }

      createSymConverter(*symConvElemPtr, from, to);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::createSymConverter(const tinyxml2::XMLElement& config, const Symbology& from, const Symbology& to)
  {
    bool created = false;

    try
    {
      for (auto symConvConfigElemPtr = config.FirstChildElement(); symConvConfigElemPtr;
           symConvConfigElemPtr->NextSiblingElement())
      {
        XMLConfig::markProcessed(symConvConfigElemPtr);

        auto nstype = symConvConfigElemPtr->Name();
        assert(nstype && *nstype);

        if (*nstype == '_')
          continue;

        auto symConverterPtr = getRegistry().createSymConverter(nstype, *this, *symConvConfigElemPtr, from, to);
        m_symConverters.emplace(std::make_tuple(from, to), std::move(symConverterPtr));

        created = true;

        break;
      }

      LOG4CXX_INFO(m_logger, "Created Symbology Converter " << from << "->" << to << '.');
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX_XML(ex, "Error creating Symbology Converter " << from << "->" << to << '.', config);
    }

    if (!created)
    {
      THROW_CONFIG_EX_XML(
          "Error creating Symbology Converter " << from << "->" << to << ": missing configuration.", config);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  const SymConverter& Controller::getSymConverter(const Symbology& fromSymbology, const Symbology& toSymbology) const
  {
    if (fromSymbology == toSymbology)
      return m_passThoughSymConverter;

    std::unique_lock lock(m_symConvertersMutex);

    auto itr = m_symConverters.find(std::make_tuple(fromSymbology, toSymbology));

    // Converter was already created
    if (itr != m_symConverters.end())
    {
      return *itr->second;
    }
    else
    {
      std::stringstream ss;
      ss << "Symbol Converter from " << fromSymbology << " to " << toSymbology << " is not configured.";
      throw ConfigException(ss.str());
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  Node* Controller::getNodeByName(const std::string_view& name) noexcept
  {
    auto itr = std::find_if(m_nodes.begin(), m_nodes.end(), [&](auto& nodePtr) { return nodePtr->getName() == name; });
    return (itr != m_nodes.end()) ? itr->get() : nullptr;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::buildFormatMap()
  {
    std::stringstream ss;

    // Run date: year
    ss << std::setfill('0') << std::setw(4) << int(m_runDate.year());
    m_formatMap.emplace('Y', ss.str());

    // Run date: month
    ss.str(std::string());
    ss.clear();
    ss << std::setfill('0') << std::setw(2) << unsigned(m_runDate.month());
    m_formatMap.emplace('m', ss.str());

    // Run date: day
    ss.str(std::string());
    ss.clear();
    ss << std::setfill('0') << std::setw(2) << unsigned(m_runDate.day());
    m_formatMap.emplace('d', ss.str());

    // Run data: KDB date
    ss.str(std::string());
    ss.clear();
    ss << std::setfill('0') << std::setw(4) << int(m_runDate.year()) << '.' << std::setw(2)
       << unsigned(m_runDate.month()) << '.' << std::setw(2) << unsigned(m_runDate.day());
    m_formatMap.emplace('K', ss.str());

    // Instance
    m_formatMap.emplace('i', m_instance);

    // Symbol range
    ss.str(std::string());
    ss.clear();
    ss << m_symbolFilter.getRangeString();
    m_formatMap.emplace('r', m_symbolFilter.getRangeString());
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Controller::reserveArenas()
  {
    for (auto& sigInfoPtr : m_sigInfos)
    {
      // Only pre-allocate for scalar signals, since we don't know what size will non-scalar signals be.
      if (sigInfoPtr->sigTypeInfo->dimCount == 0)
        m_sigAllocator.reserve(sigInfoPtr->maxSigSize);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
