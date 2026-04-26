#include "KdbPublisher.hpp"

#include <Muse2/Common/NodeBase.hpp>
#include <Muse2/Common/Registry.hpp>

#include <Muse2/Util/Misc.hpp>
#include <Muse2/Util/String.hpp>

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define KXVER 3
#include <k.h>

#include <algorithm>
#include <thread>

namespace muse2::comp
{

  namespace
  {
    enum class SignalTimestampType
    {
      TIMESTAMP,
      TIMESPAN
    };
  } // namespace
  //------------------------------------------------------------------------------------------------------------------//

  KdbPublisher::KdbPublisher(Engine& engine, const tinyxml2::XMLElement& config)
    : NodeBase(engine, config), m_symbolTable(engine.getSymbolTable()), m_outputTimeShift(engine.getOutputTimeShift())
  {
    constexpr auto ATTR_HOST = "Host";
    constexpr auto ATTR_PORT = "Port";
    constexpr auto ATTR_USERNAME = "Username";
    constexpr auto ATTR_PASSWORD = "Password";
    constexpr auto ATTR_TABLE = "Table";
    constexpr auto ATTR_BATCH_SIZE = "BatchSize";
    constexpr auto ATTR_BACKFILL = "Backfill";
    constexpr auto ATTR_BACKFILL_DATE = "BackfillDate";
    constexpr auto ATTR_RECONNECT_ATTEMPTS = "ReconnectAttempts";
    constexpr auto ATTR_RECONNECT_TIMEOUT = "ReconnectTimeoutMs";
    constexpr auto ATTR_LOG_SUPPORTED_SIGNALS = "LogSupportedSignals"; // Output to log list of signals with KDB support
    constexpr auto ATTR_SIGNAL_TIMESTAMP_TYPE = "SignalTimestampType";
    constexpr auto ELEM_SCHEMA = "Schema";

    constexpr uint32_t DEFAULT_RECONNECT_ATTEMPTS = 5;
    constexpr uint32_t DEFAULT_RECONNECT_TIMEOUT = 3000;
    constexpr uint32_t DEFAULT_BATCH_SIZE = 1000;

    std::string table;
    bool isBackfill;
    muse2::Date backfillDate;
    bool logSupportedSignals;
    SignalTimestampType timestampType;

    XMLConfig::parseAttribute(config, ATTR_HOST, m_host);
    XMLConfig::parseAttribute(config, ATTR_PORT, m_port);
    XMLConfig::parseAttribute(config, ATTR_USERNAME, m_username, std::string());
    XMLConfig::parseAttribute(config, ATTR_PASSWORD, m_password, std::string());
    XMLConfig::parseAttribute(config, ATTR_TABLE, table);
    XMLConfig::parseAttribute(config, ATTR_BATCH_SIZE, m_batchSize, DEFAULT_BATCH_SIZE);
    XMLConfig::parseAttribute(config, ATTR_BACKFILL, isBackfill, m_engine.isBulletTime());
    XMLConfig::parseAttribute(config, ATTR_BACKFILL_DATE, backfillDate, m_engine.getRunDate());
    XMLConfig::parseAttribute(config, ATTR_RECONNECT_ATTEMPTS, m_reconnectAttempts, DEFAULT_RECONNECT_ATTEMPTS);
    XMLConfig::parseAttribute(config, ATTR_RECONNECT_TIMEOUT, m_reconnectTimeout, DEFAULT_RECONNECT_TIMEOUT);
    XMLConfig::parseAttribute(config, ATTR_LOG_SUPPORTED_SIGNALS, logSupportedSignals, false);
    XMLConfig::parseEnumAttribute(config, ATTR_SIGNAL_TIMESTAMP_TYPE,
        {{SignalTimestampType::TIMESPAN, "timespan"}, {SignalTimestampType::TIMESTAMP, "timestamp"}}, timestampType,
        SignalTimestampType::TIMESTAMP);
    m_useTimespan = timestampType == SignalTimestampType::TIMESPAN;

    m_tableName = ks(const_cast<S>(table.c_str())); // NOLINT(cppcoreguidelines-pro-type-const-cast)

    m_inputSigSyms = parseSigSymList();

    if (isBackfill)
    {
      std::stringstream ss;
      ss << ".wdb.backPopulate[`date$"
         << (date::sys_days(backfillDate) - date::sys_days(Date(date::year(2000), date::month(1), date::day(1))))
                .count()
         << "]";
      m_qFunc = ss.str();
    }
    else
    {
      m_qFunc = ".u.upd";
    }

    m_schema = XMLConfig::parseListConfig<std::string, true>(*m_configPtr, ELEM_SCHEMA, m_engine);

    // clang-format off
    LOG4CXX_INFO(m_logger,
        "Config:"
           "\n  Host: " << m_host << ':' << m_port
        << "\n  Username: " << m_username
        << "\n  Table: " << table
        << "\n  Batch: " << m_batchSize
        << "\n  IsBackfill: " << isBackfill
        << "\n  qFuncCall: " << m_qFunc);
    // clang-format on

    if (logSupportedSignals)
      logListSupportedSignals();
  }

  //------------------------------------------------------------------------------------------------------------------//

  void KdbPublisher::onSignalReg(const SigName& sigName, const SigType& sigType,const SigDims& sigDims)
  {
    // Check that all signals have the same type
    const SigSym* sigSymPtr = nullptr;
    for (const auto& ss : m_inputSigSyms)
    {
      if (ss.sigNameOrRegex.match(sigName))
      {
        sigSymPtr = &ss;
        break;
      }
    }
    if (!sigSymPtr)
      return;

    const auto sigTypeInfoPtr = getRegistry().getSigTypeInfo(sigType);
    assert(sigTypeInfoPtr);

    if (!m_registeredType)
    {
      m_registeredType = sigTypeInfoPtr->sigTypeId;
    }
    else if (m_registeredType != sigTypeInfoPtr->sigTypeId)
    {
      const auto firstSigTypeInfoPtr = getRegistry().getSigTypeInfo(m_registeredType);
      assert(firstSigTypeInfoPtr);
      THROW_CONFIG_EX_XML("Signals registered for KDB publishing have different types: '"
              << firstSigTypeInfoPtr->sigType << "' and '" << sigTypeInfoPtr->sigType
              << "'. All signals must have one type!",
          *m_configPtr);
    }

    if (!m_kdbTraits)
    {
      if (!sigTypeInfoPtr->kdbTraits)
        THROW_CONFIG_EX_XML("KDB publishing is not supported for signal type '" << sigType << '\'', *m_configPtr);
      m_kdbTraits = sigTypeInfoPtr->kdbTraits.get();
    }

    const auto symIndex = m_symbolTable.getSymbolIndexCheckWildcard(sigSymPtr->symbolVenue.symbol);
    const auto venueIndex = m_symbolTable.getVenueIndexCheckWildcard(sigSymPtr->symbolVenue.venue);
    subscribe(sigType, sigName, symIndex, venueIndex, MEMBER_SIGNAL_CB(onSignal), {});
  }

  //------------------------------------------------------------------------------------------------------------------//

  void KdbPublisher::postInitialize()
  {
    if (!m_registeredType)
    {
      LOG4CXX_WARN(m_logger, "No matching signals were registered, so KDB publishing will be disabled");
      return;
    }
    assert(m_kdbTraits);

    kdbtraits::SchemaBuilderManager schemaBuilder(m_kdbLayout, m_schema);

    addCommonSchemaFields(schemaBuilder);

    m_kdbTraits->schemaBuilder(schemaBuilder);
    schemaBuilder.checkSchemaCorrectness(getRegistry().getSigTypeInfo(m_registeredType)->sigType);

    m_running = true;
    if (!connect(1))
      THROW_EX(RuntimeException, "Cannot connect to KDB database at " << m_host << ':' << m_port);
    m_kdbBuffer = kdbtraits::KdbBufferManager(m_kdbLayout, m_batchSize, m_engine.getOutputTimeShift());
  }

  //------------------------------------------------------------------------------------------------------------------//

  void KdbPublisher::preStopRx()
  {
    std::unique_lock lock(m_kdbUpdateMutex);

    if (!m_kdbBuffer.isEmptyBatch())
    {
      m_kdbBuffer.shrink();
      writeDataBuf(lock, false);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void KdbPublisher::stopRx()
  {
    m_running = false;

    m_reconnectSleep.interrupt();

    if (m_connThread.joinable())
      m_connThread.join();

    if (m_handle)
    {
      kclose(m_handle);
      m_handle = 0;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void KdbPublisher::writeDataBuf(std::unique_lock<util::SpinMutex>& lock, bool async)
  {
    auto handle = m_handle.load(std::memory_order_acquire);
    if (handle) [[likely]]
    {
      K pK = static_cast<K>(m_kdbBuffer.getRawBuffer());
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
      K result = k(async ? (-handle) : handle, const_cast<char*>(m_qFunc.c_str()), r1(static_cast<K>(m_tableName)),
          r1(pK), nullptr);

      m_kdbBuffer.reset();
      lock.unlock();

      if (!result)
      {
        LOG4CXX_ERROR(m_logger, "Network error [" << strerror(errno) << "].");
        asyncConnect();
      }
      else if (-128 == result->t)
      {
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-union-access)
        LOG4CXX_ERROR(m_logger, "Error k execution: '" << result->s << "'.");
        r0(result);
      }
      else
      {
        if (!async)
          r0(result);
      }
    }
    else
    {
      m_kdbBuffer.reset();
      lock.unlock();
      LOG4CXX_WARN(m_logger, "Dropping some data.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool KdbPublisher::onSignal(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr)
  {
    std::unique_lock lock(m_kdbUpdateMutex);

    const auto& symbolVenue = m_symbolTable.getSymbolVenueRef(symbolVenueIndex);


    if (m_useTimespan)
    {
      m_kdbBuffer.addTimespan(NanoDuration(sigPtr->time.time_since_epoch().count() % NANOS_IN_DAY));
    }
    else
    {
      m_kdbBuffer.addTimestamp(sigPtr->time);
    }

    m_kdbBuffer.addSymbol(symbolVenue.symbol); 

    // m_kdbBuffer.addSymbol(sigName).addSymbol(symbolVenue.symbol).addSymbol(symbolVenue.venue);

    if (m_kdbTraits->dataBuilder(m_kdbBuffer, *sigPtr))
    {
      m_kdbBuffer.endRow();
      if (m_kdbBuffer.isFullBatch())
        writeDataBuf(lock, true);
    }
    return true;
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool KdbPublisher::connect(uint32_t attempts)
  {
    char cred[m_username.size() + m_password.size() + 2];
    sprintf(cred, "%s:%s", m_username.c_str(), m_password.c_str());

    uint32_t attempt = 0;

    while (m_running && attempt < attempts)
    {
      attempt++;

      LOG4CXX_INFO(m_logger,
          "Connecting to " << m_host << ':' << m_port << "(attempt " << attempt << " of " << attempts << ")...");

      I handle = khpun(const_cast<char*>(m_host.c_str()), m_port, cred, m_reconnectTimeout); // NOLINT

      if (handle > 0)
      {
        m_handle.store(handle, std::memory_order_release);
        LOG4CXX_INFO(m_logger, "Connected.");
        m_kdbReconnectMutex.unlock();
        return true;
      }
      else if (handle == 0)
      {
        LOG4CXX_FATAL(m_logger, "Could not connect: authentication error.");
        m_kdbReconnectMutex.unlock();
        return false;
      }
      else if (handle == -1)
      {
        LOG4CXX_ERROR(m_logger, "Could not connect: connection error.");
      }
      else if (handle == -2)
      {
        LOG4CXX_ERROR(m_logger, "Could not connect: timeout.");
      }

      m_reconnectSleep.sleepFor(std::chrono::seconds(3), [this] { return !this->m_running; });
    }

    LOG4CXX_ERROR(m_logger, "Maximum number of connection attempts have been exhausted.");
    m_kdbReconnectMutex.unlock();
    return false;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void KdbPublisher::asyncConnect()
  {
    if (m_kdbReconnectMutex.try_lock())
    {
      kclose(m_handle);
      m_handle.store(0, std::memory_order_release);

      if (m_connThread.joinable())
        m_connThread.join();
      m_connThread = std::thread(&KdbPublisher::connect, this, m_reconnectAttempts);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void KdbPublisher::logListSupportedSignals() const
  {
    bool exist = false;
    const auto& sigTypeList = getRegistry().getSigTypeInfoList();
    for (const auto sigTypeInfoPtr : sigTypeList)
    {
      if (sigTypeInfoPtr && sigTypeInfoPtr->kdbTraits)
      {
        exist = true;

        kdbtraits::SchemaBuilder::LayoutList kdbLayout;
        kdbtraits::SchemaBuilderManager schemaBuilder(kdbLayout, {});
        addCommonSchemaFields(schemaBuilder);
        sigTypeInfoPtr->kdbTraits->schemaBuilder(schemaBuilder);
        schemaBuilder.checkSchemaCorrectness(sigTypeInfoPtr->sigType);

        LOG4CXX_INFO(m_logger,
            "KDB publisher: signal type '"
                << sigTypeInfoPtr->sigType << "' supports fields: "
                << util::inLine(kdbLayout, ", ", [](auto& out, auto& val) { out << std::get<std::string>(val); }));
      }
    }
    if (!exist)
      LOG4CXX_INFO(m_logger, "KDB publisher: there are no supported signal types");
  }

  //------------------------------------------------------------------------------------------------------------------//

  void KdbPublisher::addCommonSchemaFields(kdbtraits::SchemaBuilderManager& schemaBuilder) const
  {


    if (m_useTimespan)
      schemaBuilder.addTimespan("ts", true);
    else
      schemaBuilder.addTimestamp("ts", false);

    schemaBuilder.addSymbol("symbol");

    // schemaBuilder.addSymbol("sigName").addSymbol("symbol").addSymbol("venue");
  }

  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_NODE_TYPE({}, "KdbPublisher", [](Engine& engine, const tinyxml2::XMLElement& config) {
    return std::make_unique<KdbPublisher>(engine, config);
  });

} // namespace muse2::comp
