#pragma once

#include <log4cxx/logger.h>

#include <Muse2/Common/Engine.hpp>
#include <Muse2/Util/LPUnorderedMap.hpp>
#include <Muse2/Util/LookbackBuffer.hpp>
#include <map>

namespace muse2
{
  class SigCacheNode : public Node
  {
  public:
    static constexpr auto COMP_TYPE = "_cache";
    static constexpr auto COMP_NAME = "_cache";
    SigCacheNode(Engine &engine, const tinyxml2::XMLElement &config);

    std::string getName() const noexcept override { return COMP_NAME; }
    const SigCacheImpl &getSigCache(const SigName &sigName) const;

  private:
    log4cxx::LoggerPtr m_logger;
    Engine &m_engine;
    util::LPUnorderedMap<SigName, std::unique_ptr<SigCacheImpl>> m_caches;

    void initialize(const tinyxml2::XMLElement &config);
  };
} // namespace muse2