#include "SigCacheNode.hpp"

#include <Muse2/Common/NodeBase.hpp>
#include <Muse2/Common/XMLConfig.hpp>
#include <Muse2/Util/LookbackBuffer.hpp>
#include <Muse2/Util/Opt.hpp>
#include <Muse2/Util/String.hpp>
#include <algorithm>
#include <set>

#include "Controller.hpp"

namespace muse2
{

  SigCacheNode::SigCacheNode(Engine &engine, const tinyxml2::XMLElement &config)
      : m_logger(log4cxx::Logger::getLogger("Cache")), m_engine(engine)
  {
    constexpr auto ELEM_CACHES = "Caches";

    auto cachesElemPtr = config.FirstChildElement(ELEM_CACHES);
    XMLConfig::markProcessed(cachesElemPtr);
    if (cachesElemPtr)
      initialize(*cachesElemPtr);
  }

  void SigCacheNode::initialize(const tinyxml2::XMLElement &config)
  {
    auto &symbolTable = m_engine.getSymbolTable();

    constexpr auto CACHE_ELEM = "Cache";
    constexpr auto ATTR_LOOKBACK = "Lookback";

    for (const auto *cacheElemPtr = config.FirstChildElement(CACHE_ELEM);
         cacheElemPtr;
         cacheElemPtr = cacheElemPtr->NextSiblingElement(CACHE_ELEM))
    {
      XMLConfig::markProcessed(cacheElemPtr);

      uint32_t lookback;

      XMLConfig::parseAttribute(*cacheElemPtr, ATTR_LOOKBACK, lookback,
                                uint32_t(1));

      const char *sigsStr = cacheElemPtr->GetText();

      if (sigsStr)
      {
        auto sigs = util::splitString(sigsStr, ",", true, false);

        std::cout << sigsStr << sigs.size() << std::endl;
        std::set<SigName> sigSet;

        std::transform(sigs.begin(), sigs.end(),
                       std::inserter(sigSet, sigSet.end()),
                       [](const auto &s)
                       { return SigName(s); });
        std::cout << "step1" <<std::endl;
        for (const auto &sigName : sigSet)
        {
          auto lbsPtr = std::make_unique<SigCacheImpl>(
              symbolTable.getSymbolVenueCapacity());
          std::cout << "step2" << lbsPtr->size() << std::endl;
          auto sigBuffersPtr = lbsPtr.get();

          std::for_each(lbsPtr->begin(), lbsPtr->end(),
                        [&](auto &lb)
                        { lb = util::LookbackBuffer<SigPtr>(lookback); });
          std::cout << "step3" << std::endl;

          m_caches.emplace(sigName, std::move(lbsPtr));

          std::cout << "check Sig Name:" << sigName << std::endl;

          m_engine.subscribe(
              this, {}, sigName, SymbolIndex::UNDEFINED, VenueIndex::UNDEFINED,
              [sigBuffersPtr](const SigName &, SymbolVenueIndex symbolVenueIndex,
                              const SigPtr &sigPtr)
              {
                (*sigBuffersPtr)[symbolVenueIndex].push(sigPtr);
                return true;
              },
              [](const SigName &, SymbolVenueIndex, NanoTimestamp) {

              });
        }
      }
    }
  }

  const SigCacheImpl &SigCacheNode::getSigCache(const SigName &sigName) const
  {
    auto itr = m_caches.find(sigName);

    if (itr != m_caches.end())
    {
      return *itr->second;
    }
    else
    {
      std::stringstream ss;
      ss << "Cache for signal " << sigName << "is not configured.";
      throw ConfigException(ss.str());
    }
  }

} // namespace muse2