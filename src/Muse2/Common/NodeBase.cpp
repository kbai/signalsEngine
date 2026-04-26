#include "NodeBase.hpp"

#include "XMLConfig.hpp"

#include <Muse2/Util/Opt.hpp>
#include <Muse2/Util/String.hpp>

#include <set>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  NodeBase::NodeBase(Engine& engine, const tinyxml2::XMLElement& config)
    : m_logger(log4cxx::Logger::getLogger(config.Name())),
      m_engine(engine),
      m_configPtr(&config),
      m_symbolTable(m_engine.getSymbolTable()),
      m_alloc(m_engine.getSigAllocator())
  {
    constexpr auto ATTR_NAME = "Name";

    if (!XMLConfig::parseAttribute(config, ATTR_NAME, m_name, std::string()))
      m_name = config.Name();

    m_configPtr = &config;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::vector<SigNameOrRegex> NodeBase::parseSigList(const std::string_view& elemName) const
  {
    auto elemPtr = m_configPtr->FirstChildElement(elemName.data());
    XMLConfig::markProcessed(elemPtr);

    if (!elemPtr)
      return {SigName()};

    auto sigs = XMLConfig::parseListConfig<SigNameOrRegex>(*m_configPtr, elemName, m_engine);

    if (sigs.empty())
      sigs.emplace_back(SigName());

    return sigs;
  }

  //------------------------------------------------------------------------------------------------------------------//

  //   std::istream& operator>>(std::istream& is, SigNameOrRegex const& sigNameOrRegex)
  // {
  

  //   return is;
  // }

  // //------------------------------------------------------------------------------------------------------------------//

  // std::istream& operator>>(std::istream& is, SigSym const& sigSym)
  // {
  //   return is;
  // }

  std::vector<SigSym> NodeBase::parseSigSymList(bool singleSignal, const std::string_view& elemName) const
  {
    auto elemPtr = m_configPtr->FirstChildElement(elemName.data());
    XMLConfig::markProcessed(elemPtr);

    if (!elemPtr)
    {
      if (singleSignal)
      {
        THROW_CONFIG_EX_XML("Element " << elemName << " with signal spec is required.", *m_configPtr);
      }
      else
      {
        return {{SigName(), {SYMBOL_WILDCARD, VENUE_WILDCARD}}};
      }
    }

    auto sigSyms = XMLConfig::parseListConfig<SigSym>(*m_configPtr, elemName, m_engine);
 //   std::vector<SigSym> sigSyms;

    if (singleSignal)
    {
      std::set<SigName> sigSet;

      for (auto& sigSym : sigSyms)
      {
        if (sigSym.sigNameOrRegex.isWildcard())
        {
          THROW_CONFIG_EX_XML("Wilcard signal spec is not allowed.", *elemPtr);
        }

        auto sigNamePtr = sigSym.sigNameOrRegex.getSigName();
        assert(sigNamePtr);

        sigSet.insert(*sigNamePtr);

        if (sigSet.empty() || sigSet.size() > 1)
        {
          THROW_CONFIG_EX_XML("Element <" << elemName << "> with signal spec is required.", *elemPtr);
        }
      }
    }

    if (sigSyms.empty())
      sigSyms.push_back({SigName(), {SYMBOL_WILDCARD, VENUE_WILDCARD}});

    return sigSyms;
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
