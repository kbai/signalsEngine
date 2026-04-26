#pragma once

#include "Engine.hpp"
#include "Exception.hpp"
#include "Registry.hpp"
#include "SymbolTable.hpp"
#include "XMLConfig.hpp"

#include <log4cxx/logger.h>

#include <memory>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  class NodeBase : public Node
  {
  public:
    NodeBase(Engine& engine, const tinyxml2::XMLElement& config);
    NodeBase(const NodeBase&) = delete;
    NodeBase(NodeBase&&) = delete;
    ~NodeBase() override = default;

    NodeBase& operator=(const NodeBase&) = delete;
    NodeBase& operator=(NodeBase&&) = delete;
    std::string getName() const final { return m_name; }

  protected:
    static constexpr auto ELEM_INPUT = "Input";
    static constexpr auto TABLE_SPEC_MSG = "table-name[:column-name-or-index-1,column-name-or-index-2,...]";

    mutable log4cxx::LoggerPtr m_logger;
    Engine& m_engine;
    const tinyxml2::XMLElement* m_configPtr = nullptr;
    SymbolTable& m_symbolTable;
    SigAllocator& m_alloc;
    std::string m_name;

    PubHandle<SigHeader> registerSignal(const SigType& sigType, const SigName& sigName, const SigDims& maxSigDims = {},
        SymbolVenueIndex symbolVenueIndex = SymbolVenueIndex::UNDEFINED)
    {
      return m_engine.registerSignal(this, sigType, sigName, maxSigDims, symbolVenueIndex);
    }

    template <typename TSig>
    PubHandle<TSig> registerSignal(const SigName& sigName, const SigDims& maxSigDims = {},
        SymbolVenueIndex symbolVenueIndex = SymbolVenueIndex::UNDEFINED)
    {
      static_assert(IsSignal_v<TSig>);
      return PubHandle<TSig>::reinterpretCast(registerSignal(TSig::TYPE, sigName, maxSigDims, symbolVenueIndex));
    }

    template <typename TSig>
    PubHandle<TSig> registerSignal(
        const SigName& sigName, const SigDims& maxSigDims, const Symbol& symbol, const Venue& venue)
    {
      static_assert(IsSignal_v<TSig>);
      auto& st = m_engine.getSymbolTable();
      return PubHandle<TSig>::reinterpretCast(
          registerSignal(TSig::TYPE, sigName, maxSigDims, st.getSymbolVenueIndex(symbol, venue)));
    }

    void subscribe(const SigType& sigType, const std::variant<SigName, std::regex>& sigName, SymbolIndex symbolIndex,
        VenueIndex venueIndex, const SignalCallback& signalCallback, const BadSignalCallback& badSignalCallback)
    {
      m_engine.subscribe(this, sigType, sigName, symbolIndex, venueIndex, signalCallback, badSignalCallback);
    }

    template <typename TSig = SigHeader, typename TSigCallback>
    void subscribe(const std::variant<SigName, std::regex>& sigName, SymbolIndex symbolIndex, VenueIndex venueIndex,
        TSigCallback&& signalCallback, const BadSignalCallback& badSignalCallback = {})
    {
      static_assert(std::is_same_v<TSig, SigHeader> || IsSignal_v<TSig>);

      SigType sigType;

      if constexpr (!std::is_same_v<TSig, SigHeader>)
        sigType = TSig::TYPE;

      subscribe(
          sigType, sigName, symbolIndex, venueIndex,
          [signalCallback = std::forward<TSigCallback>(signalCallback)](
              const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr) mutable {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
            return signalCallback(sigName, symbolVenueIndex, reinterpret_cast<const SharedSig<TSig>&>(sigPtr));
          },
          badSignalCallback);
    }

    template <typename TSig = SigHeader, typename TSigCallback>
    void subscribe(const std::variant<SigName, std::regex>& sigName, TSigCallback&& signalCallback,
        const BadSignalCallback& badSignalCallback = {})
    {
      static_assert(std::is_same_v<TSig, SigHeader> || IsSignal_v<TSig>);

      subscribe<TSig, TSigCallback>(sigName, SymbolIndex::UNDEFINED, VenueIndex::UNDEFINED,
          std::forward<TSigCallback>(signalCallback), badSignalCallback);
    }

    template <typename TSig = SigHeader, typename TSigCallback>
    void subscribe(const std::vector<SigSym>& sigSyms, const TSigCallback& signalCallback,
        const BadSignalCallback& badSignalCallback = BadSignalCallback())
    {
      static_assert(std::is_same_v<TSig, SigHeader> || IsSignal_v<TSig>);

      auto& symbolTable = m_engine.getSymbolTable();

      for (auto& sigSym : sigSyms)
      {
        std::variant<SigName, std::regex> sigName;

        auto& sigNameOrRegex = sigSym.sigNameOrRegex;

        if (sigNameOrRegex.holdsSigName())
          sigName = *sigNameOrRegex.getSigName();
        else if (sigNameOrRegex.holdsRegex())
          sigName = *sigNameOrRegex.getRegex();
        else
          continue;

        SigType sigType;

        if constexpr (IsSignal_v<TSig>)
          sigType = TSig::TYPE;
        subscribe(
            sigType, sigName, symbolTable.getSymbolIndexCheckWildcard(sigSym.symbolVenue.symbol),
            symbolTable.getVenueIndexCheckWildcard(sigSym.symbolVenue.venue),
            [signalCallback](const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr) {
              // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
              return signalCallback(sigName, symbolVenueIndex, reinterpret_cast<const SharedSig<TSig>&>(sigPtr));
            },
            badSignalCallback);
      }
    }

    SigCache<SigHeader> getSigCache(const SigType& sigType, const SigName& sigName)
    {
      return m_engine.getSigCache(this, sigType, sigName);
    }

    template <typename TSig>
    SigCache<TSig> getSigCache(const SigName& sigName)
    {
      return SigCache<TSig>::reinterpretCast(getSigCache(TSig::TYPE, sigName));
    }

    std::vector<SigNameOrRegex> parseSigList(const std::string_view& elemName = ELEM_INPUT) const;
    std::vector<SigSym> parseSigSymList(bool singleSignal = false, const std::string_view& elemName = ELEM_INPUT) const;
  };

  //------------------------------------------------------------------------------------------------------------------//

  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define MEMBER_SIGNAL_CB(method)                                                                                       \
  [this](const ::muse2::SigName& sigName, ::muse2::SymbolVenueIndex symbolVenueIndex, auto& sigPtr) {                  \
    return this->method(sigName, symbolVenueIndex, sigPtr);                                                            \
  }

  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define MEMBER_BAD_SIGNAL_CB(cb)                                                                                       \
  [this](const ::muse2::SigName& sigName, ::muse2::SymbolVenueIndex symbolVenueIndex, ::muse2::NanoTimestamp time) {   \
    return this->cb(sigName, symbolVenueIndex, time);                                                                  \
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
