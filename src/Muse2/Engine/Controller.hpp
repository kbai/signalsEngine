#pragma once

#include <Muse2/Common/Engine.hpp>
#include <Muse2/Common/Exception.hpp>
#include <Muse2/Common/ExtTimeController.hpp>
#include <Muse2/Common/PriceBookLVC.hpp>
#include <Muse2/Common/Registry.hpp>
#include <Muse2/Common/ShmemInstanceInfo.hpp>
#include <Muse2/Common/SymbolTable.hpp>
#include <Muse2/Common/XMLConfig.hpp>
#include <Muse2/Common/CGraph/CGEngine.hpp>

#include <Muse2/Util/LPUnorderedMap.hpp>
#include <Muse2/Util/Misc.hpp>
#include <Muse2/Util/Opt.hpp>
#include <Muse2/Util/SpinMutex.hpp>
#include <Muse2/Util/String.hpp>

#include <boost/interprocess/mapped_region.hpp>
#include <log4cxx/logger.h>

#include <condition_variable>
#include <memory>
#include <optional>
#include <thread>
#include <unordered_map>
#include <variant>
#include <vector>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  class SigCacheNode;

  //------------------------------------------------------------------------------------------------------------------//

  class Controller : public muse2::Engine
  {
  public:
    static void setNumaNode(const XMLConfig& config);

    Controller(const std::string_view& instance, StartupMode startupMode, const XMLConfig& xmlConfig,
        std::optional<Date> runDate = {}, const std::string_view& symbolRange = {},
        std::function<void()> stopFunc = {});
    Controller(const Controller&) = delete;
    Controller(Controller&&) = delete;
    virtual ~Controller() noexcept;

    Controller& operator=(const Controller&) = delete;
    Controller& operator=(Controller&&) = delete;

    const Node& addNode(std::unique_ptr<Node>&& node);
    void start();
    void stop() noexcept;

    //----------------------------------------------------------------------------------------------------------------//
    // Engine interface
    //----------------------------------------------------------------------------------------------------------------//

    StartupMode getStartupMode() const final { return m_startupMode; }

    bool isExported() const final { return m_export; }

    const std::string& getInstance() const final { return m_instance; }

    const Symbology& getSystemSymbology() const final { return m_systemSymbology; }

    const SymbolFilter& getSymbolFilter() const final { return m_symbolFilter; }

    SymbolTable& getSymbolTable() final { return m_symbolTable; }

    const SymConverter& getSymConverter(const Symbology& fromSymbology, const Symbology& toSymbology) const final;

    PriceBook& getPriceBookForWriting(SymbolVenueIndex symbolVenueIndex) final;

    const std::vector<PriceBook>& getPriceBooks() const final;

    PriceBookLVC& getPriceBookLvc() final;

    ConsPriceBook& getConsPriceBookForWriting(SymbolIndex symbolIndex) final;

    const std::vector<ConsPriceBook>& getConsPriceBooks() const final;

    SigAllocator& getSigAllocator() final { return m_sigAllocator; }

    void subscribe(const Node* requestor, const SigType& sigType, const std::variant<SigName, std::regex>& sigName,
        SymbolIndex symbolIndex, VenueIndex venueIndex, const SignalCallback& signalCallback,
        const BadSignalCallback& badSignalCallback) final;

    std::vector<SigName> getPublishedSignals() const final;

    std::vector<SigName> getSubscribedSignals(const Node& node) const final;

    PubHandle<SigHeader> registerSignal(const Node* requestor, const SigType& sigType, const SigName& sigName,
        const SigDims& sigDims = {}, SymbolVenueIndex symbolVenueIndex = SymbolVenueIndex::UNDEFINED) final;

    const SigInfo* getSigInfo(const SigName& sigName) final;

    const Clock& getClock() const noexcept final { return *m_clockPtr; }

    const Date& getRunDate() const noexcept final { return m_runDate; }

    Clock::Duration getOutputTimeShift() const noexcept final { return m_outputTimeShift; }

    SigCache<SigHeader> getSigCache(const Node* requestor, const SigType& sigType, const SigName& sigName) final;

    const Table& getTable(const std::string_view& tableName) const final;
    const SymbolIndexedTable& getSymbolIndexedTable(const std::string_view& name) const final;
    const VenueIndexedTable& getVenueIndexedTable(const std::string_view& name) const final;
    const SymbolVenueIndexedTable& getSymbolVenueIndexedTable(const std::string_view& name) const final;
    bool isTableIndexed(const std::string_view& name, SymbolKeyID indexKey) const final;

    bool isBulletTime() const final { return m_isBulletTimeMode; }

    SigStreamHandle registerSigStream(const std::string_view& name) final;

    void closeSigStream(SigStreamHandle handle) final;

    const std::vector<std::string>& getPythonPaths() const final { return m_pythonPaths; }

    Node* getNodeByName(const std::string_view& name) noexcept;

    const FormatMap& getFormatMap() const final { return m_formatMap; }

  private:
    enum class Phase
    {
      INIT,
      POST_INIT,
      RUNNING,
      STOP,
      FINALIZED
    };

    struct FullSigInfo : public SigInfo
    {
      FullSigInfo(const SymbolTable& symbolTable, const SigName& sigName, const SigTypeInfo* sigTypeInfoArg,
          const SigDims& sigDimsArg, SigSize maxSigSizeArg)
        : sigName(sigName), dispatcher(sigTypeInfoArg->sigTypeId, symbolTable, sigName)
      {
        sigTypeInfo = sigTypeInfoArg;
        sigDims = sigDimsArg;
        maxSigSize = maxSigSizeArg;
      }

      SigName sigName;
      std::vector<const Node*> nodeInput;
      std::vector<const Node*> nodeOutput;
      bool allSymbols = false;
      std::vector<SymbolVenueIndex> symbolIndices;
      Dispatcher dispatcher;
    };

    static const Node EMPTY_NODE;

    log4cxx::LoggerPtr m_logger;
    Date m_runDate;
    const tinyxml2::XMLElement* m_configPtr;
    volatile Phase m_phase = Phase::INIT;
    Symbology m_systemSymbology;
    bool m_export;
    std::string m_instance;
    StartupMode m_startupMode;
    std::function<void()> m_stopFunc;
    SigAllocator m_sigAllocator;
    std::chrono::milliseconds m_heartbeatPeriod;
    SymbolFilter m_symbolFilter;
    FormatMap m_formatMap;
    ShmemInstanceInfo m_shmemInstanceInfo;
    SymbolTable m_symbolTable;
    std::vector<std::unique_ptr<Node>> m_nodes;
    std::vector<std::tuple<std::variant<SigName, std::regex>, SigType, SymbolIndex, VenueIndex, SignalCallback,
        BadSignalCallback, const Node*>>
        m_subscriptions;
    std::vector<std::tuple<SigName, SigType, const Node*>> m_cacheRequests;
    std::vector<std::unique_ptr<FullSigInfo>> m_sigInfos;
    std::unordered_map<SigName, FullSigInfo*> m_sigInfoMap;
    std::unique_ptr<Clock> m_clockPtr;
    Clock::Duration m_outputTimeShift;
    PassThroughSymConverter m_passThoughSymConverter;
    std::unordered_map<std::tuple<Symbology, Symbology>, std::unique_ptr<SymConverter>> m_symConverters;
    mutable std::mutex m_symConvertersMutex;
    std::unordered_map<std::string, Table> m_tables;
    std::unordered_map<std::string, SymbolIndexedTable> m_symbolIndexedTables;
    std::unordered_map<std::string, VenueIndexedTable> m_venueIndexedTables;
    std::unordered_map<std::string, SymbolVenueIndexedTable> m_symbolVenueIndexedTables;

    // Price books
    bool m_havePriceBooks = false;
    bool m_exportPriceBookLvc;
    BookSize m_priceBookTrackLevels;
    PriceBookLVC m_priceBookLvc;
    util::arena::ArenaAllocatorManager<PriceLevelNode> m_plNodeAllocatorMgr;
    std::vector<PriceBook> m_priceBooks;
    util::SpinMutex m_priceBookGivenForWritingMutex;
    std::vector<bool> m_priceBookGivenForWriting;

    // Consolidate price books
    bool m_haveConsPriceBooks = false;
    util::arena::ArenaAllocatorManager<ConsPriceLevelNode> m_plConsNodeAllocatorMgr;
    std::vector<ConsPriceBook> m_consPriceBooks;
    util::SpinMutex m_consPriceBookGivenForWritingMutex;
    std::vector<bool> m_consPriceBookGivenForWriting;

    SigCacheNode* m_sigCachePtr;
    std::vector<std::string> m_pythonPaths;
    std::vector<void*> m_dlHandles;
    std::unique_ptr<muse2::cg::CGEngine> m_cgraph;

    //----------------------------------------------------------------------------------------------------------------//
    // Bullet-time stuff
    //----------------------------------------------------------------------------------------------------------------//

    struct SigStreamInfo
    {
      SigStreamInfo(std::string name, std::mutex& mutex) : m_name(std::move(name)), m_lock(mutex, std::defer_lock_t())
      {}

      std::string m_name;

      // Saved signal
      bool m_hasSavedSig = false;
      NanoTimestamp m_savedSigTimestamp; // 0 - means no signal or fault saved
      SymbolVenueIndex m_savedSigSymbolVenueIndex;
      SigName m_savedSigName;
      SigPtr m_savedSig; // empty means "bad signal"
      const Dispatcher* m_savedSigDisp;

      bool m_running = true;
      bool m_finished = false;
      bool m_errorShown = false;
      std::condition_variable m_cv;
      std::unique_lock<std::mutex> m_lock;
    };

    using SigStreamInfoPtr = std::unique_ptr<SigStreamInfo>;

    bool m_isBulletTimeMode;
    std::mutex m_streamMutex;
    std::vector<SigStreamInfoPtr> m_sigStreams;
    std::condition_variable m_monitoringCv;
    std::thread m_monitoringThread;
    boost::interprocess::mapped_region m_extTimeControllerShmemRegion;
    volatile ExtTimeController* m_extTimeControllerPtr = nullptr;

    //----------------------------------------------------------------------------------------------------------------//
    // Methods
    //----------------------------------------------------------------------------------------------------------------//

    void terminate();
    void parseGeneralConfig(const tinyxml2::XMLElement& config);
    void parsePriceBookConfig(const tinyxml2::XMLElement& config);
    void parseConsPriceBookConfig();
    void setDateAndClock(const tinyxml2::XMLElement& config);
    void parseCachesConfig(const tinyxml2::XMLElement& config);
    void createShmemInstanceInfo();
    void loadTables(const tinyxml2::XMLElement& config);
    void loadTable(const tinyxml2::XMLElement& tableElem);
    void logTable(const std::string_view& tableName) const;
    void createIndexedTables(const tinyxml2::XMLElement& config);
    void createIndexedTable(const tinyxml2::XMLElement& tableConfig);
    void createSymbolTable(const tinyxml2::XMLElement& config);
    SymbolTable createSymbolTableObject(uint32_t symbolCapacity, uint32_t venueCapacity);
    void createPriceBooks();
    void createConsPriceBooks(BookSize trackLevels, BookSize indexSize);
    void openExternalTimeController(const std::string& shmemName);
    void loadSharedLibs(const tinyxml2::XMLElement& config);
    void unloadSharedLibs() noexcept;
    void createNodes(const tinyxml2::XMLElement& config);
    void callSignalRegCallbacks();
    void logSignalInfos();
    void checkTopology();
    void publishBulletTime(const SigName& sigName, SymbolVenueIndex symbolVenueIndex,
        std::variant<const SigPtr*, NanoTimestamp> sigOrTime, SigStreamHandle sigStreamHandle,
        const Dispatcher& dispatcher) noexcept;
    SigStreamInfo* advanceBulletTime(SigStreamInfo* curSigStreamPtr);
    void sigStreamMonitoringLoop();
    void startSigStreamMonitoring();
    void stopSigStreamMonitoring();
    void releaseAllSigStreams();
    void wireSubscriptions();
    void checkCacheRequests();
    void createSymConverters(const tinyxml2::XMLElement& config);
    void createSymConverter(const tinyxml2::XMLElement& config, const Symbology& from, const Symbology& to);
    template <typename TTableType>
    const TTableType& getIndexedTable(
        const std::string_view& name, const std::unordered_map<std::string, TTableType>& tables) const;
    template <typename TTableType>
    bool isTableIndexed(const std::string_view& name, const std::unordered_map<std::string, TTableType>& tables) const;
    void buildFormatMap();
    void reserveArenas();
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2