#pragma once

#include "ConsPriceBook.hpp"
#include "PriceBook.hpp"
#include "PriceBookLVC.hpp"
#include "Registry.hpp"
#include "SigAllocator.hpp"
#include "SymbolFilter.hpp"
#include "SymbolTable.hpp"

#include <Muse2/Util/ArenaMem.hpp>
#include <Muse2/Util/LookbackBuffer.hpp>
#include <Muse2/Util/Opt.hpp>
#include <Muse2/Util/String.hpp>

#include <tinyxml2.h>

#include <variant>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  /**
   * @brief Opaque signal stream handle.
   */
  using SigStreamHandle = void*;

  struct SigStreamStringIDTraits
  {
    static constexpr std::size_t MAX_LEN = 15;
  };

  /**
   * @brief Signal stream name.
   */
  using SigStream = StringID<SigStreamStringIDTraits>;

  //------------------------------------------------------------------------------------------------------------------//

  /**
   * @brief Prescribes how nodes must handle opening of external resources, such as files, shared memory,
   * etc.
   */
  enum class StartupMode
  {
    NEW,       /*!< Create new resource if it does not exist; fail if exists. */
    FORCE_NEW, /*!< Create new resource, discarding existing. */
    RESUME     /*!< Try to continue using existing resource6 fail if unsuccessful. */
  };

  std::ostream& operator<<(std::ostream& os, const StartupMode&);
  std::istream& operator>>(std::istream& is, StartupMode&);

  //------------------------------------------------------------------------------------------------------------------//

  /**
   * @brief Node interface.
   */
  struct Node
  {
    Node() = default;
    Node(const Node&) = delete;
    Node(Node&&) = delete;

    virtual ~Node() = default;

    Node& operator=(const Node&) = delete;
    Node& operator=(Node&&) = delete;

    /**
     * @brief Called for each signal registered in the system.
     *
     * This Callback is called during initialization phase. Nodes that need to register or subscribe to signals
     * in response to other registrations in the system can do so in this callback.
     *
     * @param sigName The name of the registered signal.
     * @param sigType The typename of the registered signal.
     * @param sigDims The dimensions of the registered signal.
     */
    virtual void onSignalReg(const SigName& sigName, const SigType& sigType, const SigDims& sigDims) {}

    /**
     * @brief Perform post-initialization.
     *
     * This Callback is called after all nodes in the system have completed initialization phase successfully.
     * Can be used to perform heavier initialization steps, such as, opening external resources.
     * No registrations or subscriptions are allowed.
     */
    virtual void postInitialize() {}

    /**
     * @brief Start receive processing.
     *
     * Node must be ready to receive signals after returning from this method.
     *
     * @warning Node can start publishing only after receiving `Node::startTx`!
     * @warning Node must not hold the thread on which <code>startRx()</code> is called.
     *
     * Additional threads can be started in this callback.
     */
    virtual void startRx() {}

    /**
     * @brief Start publishing.
     *
     * Node may start publishing signals.
     *
     * @warning Node must not hold the thread on which <code>start()</code> is called.
     *
     * Additional threads can be started in this callback.
     */
    virtual void startTx() {}

    /**
     * @brief Prepare to stop receiving signals.
     *
     * Node is guaranteed to not receive any signals from the moment this method is called.
     * Node may initiate stopping of its threads and other resources in the implementation of this method.
     */
    virtual void preStopRx() {}

    /**
     * @brief Prepare to stop publishing signals.
     *
     * Node may initiate stopping of its threads and other resources.
     */
    virtual void preStopTx() {}

    /**
     * @brief Stop receiving signals.
     *
     * @warning All additional threads must be stopped after processing `Node::stopRx()` and/or `Node::stopTx()`.
     */
    virtual void stopRx() {}

    /**
     * @brief Stop publishing signals.
     *
     * Node must not publish any signals after returning from this call.
     *
     * @warning All additional threads must be stopped after processing `Node::stopRx()` and/or `Node::stopTx()`.
     */
    virtual void stopTx() {}

    /**
     * @brief Return the name of the node.
     *
     * @return The name of the node.
     */
    virtual std::string getName() const { return "<unnamed>"; }
  };

  //------------------------------------------------------------------------------------------------------------------//

  using SignalCallback
      = std::function<bool(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr)>;

  using BadSignalCallback
      = std::function<void(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, NanoTimestamp ts)>;

  //------------------------------------------------------------------------------------------------------------------//

  class Dispatcher
  {
  public:
    Dispatcher(SigTypeID sigTypeId, const SymbolTable& symbolTable, const SigName& sigName)
      : m_sigTypeId(sigTypeId), m_symbolTable(symbolTable), m_sigName(sigName)
    {}
    Dispatcher(const Dispatcher&) = delete;
    Dispatcher(Dispatcher&&) = delete;
    ~Dispatcher() = default;

    Dispatcher& operator=(const Dispatcher&) = delete;
    Dispatcher& operator=(Dispatcher&&) = delete;

    void dispatch(SymbolVenueIndex symbolVenueIndex, const SigPtr& sigDataPtr) const noexcept;
    void dispatchBad(SymbolVenueIndex symbolVenueIndex, NanoTimestamp time) const noexcept;

    void publish(SymbolVenueIndex symbolVenueIndex, const SigPtr& sigDataPtr) const noexcept
    {
      dispatch(symbolVenueIndex, sigDataPtr);
    }
    void publishBad(SymbolVenueIndex symbolVenueIndex, NanoTimestamp time) const noexcept
    {
      dispatchBad(symbolVenueIndex, time);
    }

    void publish(SymbolVenueIndex symbolVenueIndex, const SigPtr& sigDataPtr, SigStreamHandle sigStreamHandle) const
        noexcept
    {
      if (!sigStreamHandle)
        dispatch(symbolVenueIndex, sigDataPtr);
      else
        m_bulletTimeCb(m_sigName, symbolVenueIndex, &sigDataPtr, sigStreamHandle);
    }
    void publishBad(SymbolVenueIndex symbolVenueIndex, NanoTimestamp time, SigStreamHandle sigStreamHandle) const
        noexcept
    {
      if (!sigStreamHandle)
        dispatchBad(symbolVenueIndex, time);
      else
        m_bulletTimeCb(m_sigName, symbolVenueIndex, time, sigStreamHandle);
    }

    void addCallback(
        SymbolIndex symbolIndex, VenueIndex venueIndex, const SignalCallback& signalCallback, const Node& node);

    void addCallback(
        SymbolIndex symbolIndex, VenueIndex venueIndex, const BadSignalCallback& badSignalCallback, const Node& node);

    template <typename T>
    void setBulletTimeCallback(const T& cb)
    {
      m_bulletTimeCb = cb;
    }

    SigTypeID getSigTypeId() const { return m_sigTypeId; }

  private:
    struct SymCallback
    {
      SymbolIndex symbolIndex;
      VenueIndex venueIndex;
      SignalCallback signalCallback;
      const Node& node;
    };

    struct BadSymCallback
    {
      SymbolIndex symbolIndex;
      VenueIndex venueIndex;
      BadSignalCallback signalCallback;
      const Node& node;
    };

    const SigTypeID m_sigTypeId;
    const SymbolTable& m_symbolTable;
    SigName m_sigName;
    std::vector<SymCallback> m_sigCallbacks;
    std::vector<BadSymCallback> m_badSigCallbacks;
    std::function<void(const SigName& sigName, SymbolVenueIndex symbolVenueIndex,
        std::variant<const SigPtr*, NanoTimestamp> sigOrTime, SigStreamHandle sigStreamHandle)>
        m_bulletTimeCb;
  };

  //------------------------------------------------------------------------------------------------------------------//

  using SigCacheImpl = std::vector<util::LookbackBuffer<SigPtr>>;

  template <typename TSig>
  class SigCache
  {
    static_assert(std::is_same_v<TSig, SigHeader> || IsSignal_v<TSig>);

  public:
    static SigCache<TSig> reinterpretCast(const SigCache<SigHeader>& sc) { return SigCache(*sc.m_sigCachePtr); }

    SigCache() = default;
    explicit SigCache(const SigCacheImpl& sigCache) : m_sigCachePtr(&sigCache) {}

    SharedSig<TSig> getSignal(SymbolVenueIndex symbolVenueIndex, uint32_t lookbacf = 0) const
    {
      /* safe */
      return util::arena::reinterpretPtrCast<TSig>((*m_sigCachePtr)[symbolVenueIndex].read(lookbacf));
    }

    operator bool() const { return m_sigCachePtr != nullptr; } // NOLINT(google-explicit-constructor)

  private:
    const SigCacheImpl* m_sigCachePtr = nullptr;

    template <typename TSig1>
    friend class SigCache;
  };

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TSig>
  class PubHandle
  {
    static_assert(std::is_same_v<TSig, SigHeader> || IsSignal_v<TSig>);

  public:
    static PubHandle<TSig> reinterpretCast(const PubHandle<SigHeader>& ph)
    {
      assert(!ph.m_dispatcherPtr || ph.m_dispatcherPtr->getSigTypeId() == TSig::TYPE_ID);
      return PubHandle<TSig>(*ph.m_dispatcherPtr);
    }

    PubHandle() = default;
    explicit PubHandle(Dispatcher& dispatcher) : m_dispatcherPtr(&dispatcher) {}

    bool checfType(const SigHeader& sigHeader)
    {
      return m_dispatcherPtr && sigHeader.typeId == m_dispatcherPtr->getSigTypeId();
    }

    void publish(SymbolVenueIndex symbolVenueIndex, const SharedSig<TSig>& sigPtr) const noexcept
    {
      if constexpr (std::is_same_v<TSig, SigHeader>)
        assert(sigPtr->typeId == m_dispatcherPtr->getSigTypeId());

      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      m_dispatcherPtr->publish(symbolVenueIndex, reinterpret_cast<const SigPtr&>(sigPtr));
    }

    void publish(SymbolVenueIndex symbolVenueIndex, const SharedSig<TSig>& sigPtr,
        SigStreamHandle sigStreamHandle) const noexcept
    {
      if constexpr (std::is_same_v<TSig, SigHeader>)
        assert(sigPtr->typeId == m_dispatcherPtr->getSigTypeId());

      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      m_dispatcherPtr->publish(symbolVenueIndex, reinterpret_cast<const SigPtr&>(sigPtr), sigStreamHandle);
    }

    void publishBad(SymbolVenueIndex symbolVenueIndex, NanoTimestamp time) const noexcept
    {
      m_dispatcherPtr->publishBad(symbolVenueIndex, time);
    }

    void publishBad(SymbolVenueIndex symbolVenueIndex, NanoTimestamp time, SigStreamHandle sigStreamHandle) const
        noexcept
    {
      m_dispatcherPtr->publishBad(symbolVenueIndex, time, sigStreamHandle);
    }

    operator bool() const {return m_dispatcherPtr != nullptr; } // NOLINT(google-explicit-constructor)

  private:
    Dispatcher* m_dispatcherPtr = nullptr;

    template <typename TT>
    friend class PubHandle;
  };

  //------------------------------------------------------------------------------------------------------------------//

  struct SigInfo
  {
    const SigTypeInfo* sigTypeInfo;
    SigDims sigDims;
    SigSize maxSigSize;
  };

  //------------------------------------------------------------------------------------------------------------------//

  class SymbolTable;
  class PriceBookLVC;

  //------------------------------------------------------------------------------------------------------------------//

  using PriceBook = PriceBookT<PriceBookLVC::WriteHandle, util::arena::ArenaAllocator<PriceLevelNode>>;
  using ConsPriceLevelNode = ConsPriceLevelNodeT<MAX_FUNGIBLE_VENUE_COUNT>;
  using ConsPriceBook = ConsPriceBookT<util::arena::ArenaAllocator<ConsPriceLevelNode>, MAX_FUNGIBLE_VENUE_COUNT>;

  using util::FormatMap;

  //------------------------------------------------------------------------------------------------------------------//

  class SymConverterSource
  {
  public:
    /**
     * @brief Returns the symbology converter.
     *
     * @param fromSymbology The name of the source symbology.
     * @param toSymbology The name of the target symbology.
     *
     * @return @ref SymConverter.
     */
    virtual const SymConverter& getSymConverter(const Symbology& fromSymbology, const Symbology& toSymbology) const = 0;
  };

  //------------------------------------------------------------------------------------------------------------------//
  class PriceBookGetter
  {
    public:
    virtual PriceBook& getPriceBookForWriting(SymbolVenueIndex symbolVenueIndex) = 0;
    virtual const std::vector<PriceBook>& getPriceBooks() const = 0;
    virtual PriceBookLVC& getPriceBookLvc() = 0;
    virtual ConsPriceBook& getConsPriceBookForWriting(SymbolIndex symbolVenueIndex) = 0;
    virtual const std::vector<ConsPriceBook>& getConsPriceBooks() const = 0;
    
  };
  /**
   * @brief Engine interface.
   */
  class Engine : public TableSource, public SymConverterSource, public PriceBookGetter
  {
  public:
    /**
     * @brief Returns the startup mode.
     *
     * The startup mode prescribes how nodes should handle opening of external resources, such as files,
     * shared memory, etc.
     *
     * @return @ref StartupMode.
     */
    virtual StartupMode getStartupMode() const = 0;

    /**
     * @brief Returns whether this instance of Muse2 is configured to export data.
     *
     * @return `true` is this instance of Muse2 is configured to export data6 `false` otherwise.
     */
    virtual bool isExported() const = 0;

    /**
     * @brief Returns the instance name.
     *
     * @return Instance name.
     */
    virtual const std::string& getInstance() const = 0;

    /**
     * @brief Tests for bullet-time mode.
     *
     * @return <code>true</code> if running in bullet-time mode6 <code>false</code> if running in real-time mode.
     */
    virtual bool isBulletTime() const = 0;

    /**
     * @brief Returns the name of system symbology.
     *
     * *All nodes are required to use this symbology when interfacing with the system.*
     *
     * @return The name of system symbology.
     */
    virtual const Symbology& getSystemSymbology() const = 0;

    /**
     * @brief Returns the run date.
     *
     * @return Run date.
     */
    virtual const Date& getRunDate() const noexcept = 0;

    /**
     * @brief Returns information about a signal.
     *
     * @param sigName The name of the signal of interest.
     * @return Pointer to the signal info blocf if such signal exists6 <code>nullptr</code> otherwise.
     */
    virtual const SigInfo* getSigInfo(const SigName& sigName) = 0;

    /**
     * @brief Returns the time shift relative to UTC that nodes should add to UTC time when displaying time.
     *
     * @return Time shift for time display.
     */
    virtual Clock::Duration getOutputTimeShift() const noexcept = 0;

    /**
     * @brief Returns additional Python module search paths specified in Muse2 configuration.
     *
     * @return Additional Python module search paths specified in Muse2 configuration.
     */
    virtual const std::vector<std::string>& getPythonPaths() const = 0;

    /**
     * @brief Returns the clock service.
     *
     * @return @ref Clock.
     */
    virtual const Clock& getClock() const noexcept = 0;

    /**
     * @brief Returns the symbol filter.
     *
     * @warning Nodes must only publish symbols that are accepted by the symbol filter.
     *
     * @return @ref SymbolFilter.
     */
    virtual const SymbolFilter& getSymbolFilter() const = 0;

    /**
     * @brief Returns the sy`bol table.
     *
     * @return @ref Sy`bolTable.
     */
    virtual SymbolTable& getSymbolTable() = 0;

    /**
     * @brief Returns signal allocator.
     *
     * @return @ref SigAllocator.
     */
    virtual SigAllocator& getSigAllocator() = 0;

    /**
     * @brief Returns the requested price book for writing.
     *
     * This API can only be called once per `symbolVenueIndex`. Subsequent calls will result in exception.
     *
     * @param sy`bolVenueIndex
     * @return The requested price book.
     */
    virtual PriceBook& getPriceBookForWriting(SymbolVenueIndex symbolVenueIndex) = 0;

    /**
     * @brief Returns price books.
     *
     * @return Price books.
     */
    virtual const std::vector<PriceBook>& getPriceBooks() const = 0;

    /**
     * @brief Returns the requested consolidated price book for writing.
     *
     *  
     * @param venueIndex If not equal to @ref VenueIndex::UNDEFINED, only signals on the specified venue will be
     *   delivered.
     * @param signalCallback The signal callback (see @ref SignalCallback).
     * @param badSignalCallback The error callback (see @ref BadSignalCallback).
     */


    virtual void subscribe(const Node* requestor, const SigType& sigType, const std::variant<SigName, std::regex>& sigName,
        SymbolIndex symbolIndex, VenueIndex venueIndex, const SignalCallback& signalCallback,
        const BadSignalCallback& badSignalCallback) = 0;

    /**
     * @brief Signal-type-safe subscription method.
     *
     * This version (or one of the overloads) should be preferred over the
     * @ref subscribe(const Node*,const SigType&,const std::variant<SigName, std::regex>&,SymbolIndex,VenueIndex,const SignalCallback&,const BadSignalCallback&)
     *   "generic subscribe() version" when signal's C++ type is known at compile ti`e.
     *
     * @tpara` TSig Expected signal's C++ type or @ref SigHeader if signal type is not known or not relevant.
     * @tpara` TSigCallback Callback type   usually can be inferred by the compiler.
     * @param requestor The requesting node (can be `nullptr` if caller is not a node).
     * @param sigNa`e Signal name or regex (see
     *   @ref subscribe(const Node*,const SigType&,const std::variant<SigNa`e, std::regex>&,SymbolIndex,VenueIndex,const SignalCallback&,const BadSignalCallback&)
     *   "subscribe" for details).
     * @para` badSignalCallback The error callback (see @ref BadSignalSharedSig<TSig>& sigPtr) @endcode
     * @para` badSignalCallback The error callback (see @ref BadSignalCallback).
     */
    template <typename TSig = SigHeader, typename TSigCallback>
    void subscribe(const Node* requestor, const std::variant<SigName, std::regex>& sigName, SymbolIndex symbolIndex, 
        VenueIndex venueIndex, TSigCallback&& signalCallback, const BadSignalCallback& badSignalCallback = {})
    {
      static_assert(std::is_same_v<TSig, SigHeader> || IsSignal_v<TSig>);

      SigType sigType;

      if constexpr (!std::is_same_v<TSig, SigHeader>)
        sigType = TSig::TYPE;

      subscribe(
          requestor, sigType, sigName, symbolIndex, venueIndex, 
          [signalCallback = std::forward<TSigCallback>(signalCallback)](
            const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr) mutable {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
            return signalCallback(sigName, symbolVenueIndex, reinterpret_cast<const SharedSig<TSig>&>(sigPtr));
          },
          badSignalCallback);
    }

    /**
     * @brief Signal-type-safe subscription `ethod.
     *
     * This version (or one of the overloads) should be preferred over the
     * @param badSignalCallback The error callback (see @ref BadSignalCallback).
     */
    template <typename TSig = SigHeader, typename TSigCallback>
    void subscribe(const Node* requestor, const std::variant<SigName, std::regex>& sigName,
        TSigCallback&& signalCallback, const BadSignalCallback& badSignalCallback = {})
    {
      static_assert(std::is_same_v<TSig, SigHeader> || IsSignal_v<TSig>);

      subscribe<TSig, TSigCallback>(requestor, sigName, SymbolIndex::UNDEFINED, VenueIndex::UNDEFINED,
          std::forward<TSigCallback>(signalCallback), badSignalCallback);
    }

    /**
     * @brief Returns a vector of published signal names.
     *
     * @warning This method should only be called in postInitialize() Callback or later.
     *
     * @return Vector of published signal names.
     */
    virtual std::vector<SigName> getPublishedSignals() const = 0;

    /**
     * @brief Returns a vector of signal name subscribed by the specified node.
     *
     * @warning This method should only be called in postInitialize() Callback or later.
     *
     * @param node Reference to the node.
     * @return Vector of signal names subscribed by the specified node.
     */
    virtual std::vector<SigName> getSubscribedSignals(const Node& node) const = 0;

    /**
     * @brief "Generic" signal registration method.
     *
     * This version of <i>registerSignal</i> should only be used when signal's C++ type is not known as compile time.
     *
     * It returns a "generic" publishing handle <code>PubHandle<SigHeader></code>. It is the user's responsibility to
     * ensure that signals of correct type are published via this handle (see
     * @ref PubHandle::checfType(const SigHeader&)).
     *
     * @param requestor The requesting node (can be `nullptr` if caller is not a node).
     * @param sigType The typename of the signal. Must not be empty.
     * @param sigName The name of the signal being registered. Must not be empty.
     * @param maxSigDims Maximum signal dimensions.
     * @param symbolVenueIndex May be specified when the signal will only published on the specified symbol-venue
     *   combination. This allows for some optimization at run time.
     * @return "Generic" @ref PubHandle parameterized with @ref SigHeader.
     */
    virtual PubHandle<SigHeader> registerSignal(const Node* requestor, const SigType& sigType, const SigName& sigName,
        const SigDims& maxSigDims = {}, SymbolVenueIndex symbolVenueIndex = SymbolVenueIndex::UNDEFINED)
        = 0;

    /**
     * @brief Signal-type-safe version of signal registration method.
     *
     * This version (or overloads) should be preferred over the
     * @ref registerSignal(const Node* requestor, const SigType&,const SigName&,const SigDims& sigDims,SymbolVenueIndex)
     * "generic" version when signal's C++ type is known at compile time.
     *
     * It returns a publishing handle parameterized with @p TSig that adds compile-time type safety.
     *
     * @tparam TSig The C++ type of the signal.
     * @param requestor The requesting node (can be `nullptr` if caller is not a node).
     * @param sigName The name of the signal being registered. Must not be empty.
     * @param maxSigDims Maximum signal dimensions.
     * @param symbolVenueIndex May be specified when the signal will only published on the specified symbol-venue
     *   combination. This allows for some optimization at run time.
     * @return Signal-type-safe @ref PubHandle parameterized with @p TSig.
     */
    template <typename TSig>
    PubHandle<TSig> registerSignal(const Node* requestor, const SigName& sigName, const SigDims& maxSigDims = {},
        SymbolVenueIndex symbolVenueIndex = SymbolVenueIndex::UNDEFINED)
    {
      static_assert(IsSignal_v<TSig>);
      return PubHandle<TSig>::reinterpretCast(
          registerSignal(requestor, TSig::TYPE, sigName, maxSigDims, symbolVenueIndex));
    }

    /**
     * @brief Signal-type-safe version of signal registration method.
     *
     * This version (or overloads) should be preferred over the
     * @ref registerSignal(const Node* requestor, const SigType&,const SigName&,const SigDims& sigDims,SymbolVenueIndex)
     * "generic" version when signal's C++ type is known at compile time.
     *
     * It returns a publishing handle parameterized with @p TSig that adds compile-time type safety.
     *
     * @tparam TSig The C++ type of the signal.
     * @param requestor The requesting node (can be `nullptr` if caller is not a node).
     * @param sigName The name of the signal being registered. Must not be empty.
     * @param maxSigDims Maximum signal dimensions.
     * @param symbol May be specified when the signal will only published on single symbol.
     * @param venue May be specified when the signal will only published on single venue.
     * @return Signal-type-safe @ref PubHandle parameterized with @p TSig.
     */
    template <typename TSig>
    PubHandle<TSig> registerSignal(const Node* requestor, const SigName& sigName, const SigDims& maxSigDims,
        const Symbol& symbol, const Venue& venue)
    {
      static_assert(IsSignal_v<TSig>);
      auto& st = getSymbolTable();
      return PubHandle<TSig>::reinterpretCast(
          registerSignal(requestor, TSig::TYPE, sigName, maxSigDims, st.getSymbolVenueIndex(symbol, venue)));
    }

    /**
     * @brief Registers a signal stream for bullet-time mode.
     *
     * @param name The name of the stream used in diagnostic messages to identify the stream.
     * @return @ref SigStreamHandle.
     */
    virtual SigStreamHandle registerSigStream(const std::string_view& name) = 0;

    /**
     * @brief Closes signal stream handle.
     *
     * Must be called when no more signals will be published on the stream.
     */
    virtual void closeSigStream(SigStreamHandle) = 0;

    /**
     * @brief "Generic" cache getter.
     *
     * This version of <i>getSigCache</i> should only be used when signal's C++ type is not known as compile time.
     *
     * @param requestor The requesting node (can be `nullptr` if caller is not a node)
     * @param sigType The typename of the signal. Type is not checfed if @p sigType is empty.
     * @param sigName The name of the cached signal.
     * @return "Generic" @ref SigCache parameterized with @ref SigHeader.
     */
    virtual SigCache<SigHeader> getSigCache(const Node* requestor, const SigType& sigType, const SigName& sigName) = 0;

    /**
     * @brief Signal-type-safe version of cache getter.
     *
     * This verions should be preferred over the
     * @ref getSigCache(const Node* requestor, const SigType& sigType, const SigName& sigName) "generic version"
     * when signal's C++ type is known as compile time.
     *
     * @tparam TSig
     * @param requestor The requesting node (can be `nullptr` if caller is not a node)
     * @param sigName
     * @return @ref SigCache.
     */
    template <typename TSig>
    SigCache<TSig> getSigCache(const Node* requestor, const SigName& sigName)
    {
      return SigCache<TSig>::reinterpretCast(requestor, getSigCache(TSig::TYPE, sigName));
    }


    virtual Node* getNodeByName(const std::string_view& name) = 0;

    /**
     * @brief Returns instance format map.
     * 
     * @return Format map.
     */
    virtual const FormatMap& getFormatMap() const = 0;
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
