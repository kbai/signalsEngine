#include "Registry.hpp"

#include <Muse2/Common/Engine.hpp>
#include <Muse2/Common/Exception.hpp>

#include <Muse2/Common/CGraph/CGNode.hpp>

#include <log4cxx/logger.h>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  namespace
  {
    //----------------------------------------------------------------------------------------------------------------//

    log4cxx::LoggerPtr g_logger = log4cxx::Logger::getLogger("Registry");
    std::unique_ptr<Registry> g_registryPtr;
    util::SpinMutex g_registryPtrMutex;

    //----------------------------------------------------------------------------------------------------------------//

    std::string nsType(const std::string_view& ns, const std::string_view& type)
    {
      std::stringstream ss;

      if (ns.empty())
        ss << type;
      else
        ss << ns << ':' << type;

      return ss.str();
    }

    //----------------------------------------------------------------------------------------------------------------//


    template <typename TMap, typename TBuilder>
    void registerObject(const std::string_view& ns, const std::string_view& type, const TBuilder& builder, TMap& map,
        const std::string_view& displayObjectType)
    {
      const auto nstype = nsType(ns, type);
    std::cout << "register node builder" << nstype << std::endl;

      auto result = map.emplace(nstype, builder);

      if (!result.second)
      {
        std::cerr << "Trying to register " << displayObjectType << " of type " << nstype
                  << " but the type is already registered." << std::endl;
        exit(1);
      }
    }

    template <typename TMap>
    void unregisterObject(const std::string_view& ns, const std::string_view& type, TMap& map)
    {
      const auto nstype = nsType(ns, type);
      map.erase(nstype);
    }

    //----------------------------------------------------------------------------------------------------------------//
  } // namespace

  //------------------------------------------------------------------------------------------------------------------//


  Registry& getRegistry()
  {
    std::scoped_lock lock(g_registryPtrMutex);

    if (!g_registryPtr)
      g_registryPtr = std::make_unique<Registry>();

    return *g_registryPtr;
  }

  //------------------------------------------------------------------------------------------------------------------//
  Registry::Registry() { m_sigTypeIdIndex.reserve(50); }

  //------------------------------------------------------------------------------------------------------------------//

  void Registry::registerNodeType(const std::string_view& ns, const std::string_view& type, const NodeBuilder& builder)
  {
    registerObject(ns, type, builder, m_nodeBuilders, "Node Type");
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Registry::unregisterNodeType(const std::string_view& ns, const std::string_view& type)
  {
    unregisterObject(ns, type, m_nodeBuilders);
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::unique_ptr<Node> Registry::createNode(
      const std::string_view& nstype, Engine& engine, const tinyxml2::XMLElement& config)
  {
    // TODO: use C++20 template find()
    auto itr = m_nodeBuilders.find(std::string(nstype.data(), nstype.size()));

    if (itr == m_nodeBuilders.end())
    {
      THROW_CONFIG_EX("Unknown Node Type '" << nstype << "'.");
    }

    return itr->second(engine, config);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Registry::registerSignalType(const SigTypeInfo& sigTypeInfo)
  {
    auto result = m_sigTypeMap.emplace(sigTypeInfo.sigType, std::make_unique<SigTypeInfo>(sigTypeInfo));

    if (!result.second)
    {
      std::cerr << "Trying to register Signal of type " << sigTypeInfo.sigType << " but the type is already registered."
                << std::endl;
      exit(1);
    }

    auto sigTypeId = sigTypeInfo.sigTypeId;

    if (m_sigTypeIdIndex.size() <= sigTypeId)
      m_sigTypeIdIndex.resize(sigTypeId + 1, nullptr);

    if (m_sigTypeIdIndex[sigTypeId] != nullptr)
    {
      std::cerr << "Duplicate Signal Type ID registered: " << sigTypeInfo.sigType << '/' << int(sigTypeId) << '.'
                << std::endl;
      exit(1);
    }

    m_sigTypeIdIndex[sigTypeId] = result.first->second.get();
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Registry::registerSymConverterType(
      const std::string_view& ns, const std::string_view& type, const SymConverterBuilder& builder)
  {
    registerObject(ns, type, builder, m_symConverterBuilders, "Symbol Converter");
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Registry::unregisterSymConverterType(const std::string_view& ns, const std::string_view& type)
  {
    unregisterObject(ns, type, m_symConverterBuilders);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Registry::registerTableLoaderType(
      const std::string_view& ns, const std::string_view& type, const TableLoader& tableLoader)
  {
    registerObject(ns, type, tableLoader, m_tableLoaders, "Table Loader");
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Registry::unregisterTableLoaderType(const std::string_view& ns, const std::string_view& type)
  {
    unregisterObject(ns, type, m_tableLoaders);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Registry::registerCGNodeBuilder(
      const std::string_view& ns, const std::string_view& type, const CGNodeBuilder& builder)
  {
    std::cout << "register CG node builder" << std::endl;
    registerObject(ns, type, builder, m_cgNodeBuilders, "CG Node");
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Registry::unregisterCGNodeBuilder(const std::string_view& ns, const std::string_view& type)
  {
    unregisterObject(ns, type, m_cgNodeBuilders);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Registry::registerCGListenerBuilder(
      const std::string_view& ns, const std::string_view& type, const CGListenerBuilder& builder)
  {
    registerObject(ns, type, builder, m_cgListenerBuilders, "CG Listener");
  }

  //------------------------------------------------------------------------------------------------------------------//

  void Registry::unregisterCGListenerBuilder(const std::string_view& ns, const std::string_view& type)
  {
    unregisterObject(ns, type, m_cgListenerBuilders);
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::unique_ptr<cg::CGListener> Registry::createCGListener(
      const std::string_view& nstype, cg::CGEngine& cgEngine, const tinyxml2::XMLElement& config)
  {
    auto itr = m_cgListenerBuilders.find(std::string(nstype.data(), nstype.size()));

    if (itr != m_cgListenerBuilders.end())
      return itr->second(cgEngine, config);
    else
      THROW_CONFIG_EX("Unknown CGNode Listener '" << nstype << "'.");
  }

  //------------------------------------------------------------------------------------------------------------------//
  CGNodeVector Registry::createCGNodes(
      const std::string_view& nstype, cg::CGEngine& cgEngine, const tinyxml2::XMLElement& config)
  {
    auto itr = m_cgNodeBuilders.find(std::string(nstype.data(), nstype.size()));

    if (itr != m_cgNodeBuilders.end())
      return itr->second(cgEngine, config);
    else
      THROW_CONFIG_EX("Unknown CGNode Builder '" << nstype << "'.");
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::unique_ptr<SymConverter> Registry::createSymConverter(const std::string_view& nstype, Engine& engine,
      const tinyxml2::XMLElement& config, const Symbology& fromSymbology, const Symbology& toSymbology)
  {
    auto itr = m_symConverterBuilders.find(std::string(nstype.data(), nstype.size()));

    if (itr == m_symConverterBuilders.end())
    {
      THROW_CONFIG_EX("Unknown Symbology Converter '" << nstype << "'.");
    }

    return itr->second(engine, config, fromSymbology, toSymbology);
  }

  //------------------------------------------------------------------------------------------------------------------//

  Table Registry::loadTable(const std::string_view& nstype, Engine& engine, const tinyxml2::XMLElement& config)
  {
    // TODO: use C++20 template find()
    auto itr = m_tableLoaders.find(std::string(nstype.data(), nstype.size()));

    if (itr == m_tableLoaders.end())
    {
      THROW_CONFIG_EX("Unknown Table Loader '" << nstype << "'.");
    }

    return itr->second(engine, config);
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigTypeID getNextSignalTypeId()
  {
    static SigTypeID nextId = 1;
    return nextId++;
  }
}

  //------------------------------------------------------------------------------------------------------------------//
