#pragma once

#include "Signal.hpp"
#include "Table.hpp"

#include <Muse2/Util/Opt.hpp>

#include <functional>
#include <iostream>
#include <memory>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <variant>
#include <vector>

namespace tinyxml2
{
  class XMLElement;
} // end namespace tinyxml2

namespace muse2::cg
{
  class CGEngine;
  class CGNode;
  class CGListener;
} // namespace muse2::cg
namespace muse2::kdbtraits
{
  class SchemaBuilder;
  class Buffer;
} // namespace muse2::kdbtraits
namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  struct Node;
  class Engine;

  using NodeBuilder = std::function<std::unique_ptr<Node>(Engine& engine, const tinyxml2::XMLElement& config)>;
  using SymConverterBuilder = std::function<std::unique_ptr<SymConverter>(
      Engine& engine, const tinyxml2::XMLElement& config, const Symbology& from, const Symbology& to)>;
  using PrettyPrinter = void (*)(std::ostream& os, const SigHeader& sigData);
  using CSVPrinter = void (*)(std::ostream& os, const SigHeader& sig);
  using CSVHeaderGetter = std::vector<std::string> (*)(const SigDims& sigDims);
  using SigSizer = SigSize (*)(const SigDims& sigDims);
  using TableLoader = std::function<Table(Engine& engine, const tinyxml2::XMLElement& config)>;

  using CGNodeVector = std::vector<std::unique_ptr<cg::CGNode>>;
  using CGNodeBuilder = std::function<CGNodeVector(cg::CGEngine&, const tinyxml2::XMLElement&)>;
  using CGListenerBuilder = std::function<std::unique_ptr<cg::CGListener>(cg::CGEngine&, const tinyxml2::XMLElement&)>;

  struct KdbTraits
  {
    using SchemaBuilderFnc = void (*)(kdbtraits::SchemaBuilder& builder);
    using DataBuilderFnc = bool (*)(kdbtraits::Buffer& buffer, const SigHeader& sig);
    KdbTraits(SchemaBuilderFnc schemaBuilder, DataBuilderFnc dataBuilder)
      : schemaBuilder(schemaBuilder), dataBuilder(dataBuilder)
      {}
     
    SchemaBuilderFnc schemaBuilder;
    DataBuilderFnc dataBuilder;
  };

  //------------------------------------------------------------------------------------------------------------------//

  struct SigTypeInfo
  {
    SigType sigType;
    SigTypeID sigTypeId;
    SigDimCount dimCount;
    bool isStandardLayout;
    bool isTriviallyCopyable;
    SigSizer sigSizer;
    PrettyPrinter prettyPrinter;
    CSVPrinter csvPrinter;
    CSVHeaderGetter csvHeaderGetter;
    std::shared_ptr<KdbTraits> kdbTraits;
  };

  //------------------------------------------------------------------------------------------------------------------//

  struct Registry
  {
    Registry();
    Registry(const Registry&) = delete;
    Registry(Registry&&) = delete;
    ~Registry() noexcept = default;

    Registry& operator=(const Registry&) = delete;
    Registry& operator=(Registry&&) = delete;

    void registerNodeType(const std::string_view& ns, const std::string_view& type, const NodeBuilder& builder);
    void unregisterNodeType(const std::string_view& ns, const std::string_view& type);
    std::unique_ptr<Node> createNode(
        const std::string_view& nstype, Engine& engine, const tinyxml2::XMLElement& config);

    void registerSignalType(const SigTypeInfo& sigTypeInfo);

    void registerSymConverterType(
        const std::string_view& ns, const std::string_view& type, const SymConverterBuilder& builder);
    void unregisterSymConverterType(const std::string_view& ns, const std::string_view& type);
    std::unique_ptr<SymConverter> createSymConverter(const std::string_view& nstype, Engine& engine,
        const tinyxml2::XMLElement& config, const Symbology& from, const Symbology& to);

    void registerTableLoaderType(const std::string_view& ns, const std::string_view& type, const TableLoader& loader);
    void unregisterTableLoaderType(const std::string_view& ns, const std::string_view& type);
    Table loadTable(const std::string_view& nstype, Engine& engine, const tinyxml2::XMLElement& config);

    void registerCGNodeBuilder(const std::string_view& ns, const std::string_view& type, const CGNodeBuilder& builder);
    void unregisterCGNodeBuilder(const std::string_view& ns, const std::string_view& type);
    CGNodeVector createCGNodes(const std::string_view& nstype, cg::CGEngine&, const tinyxml2::XMLElement&);

    void registerCGListenerBuilder(
        const std::string_view& ns, const std::string_view& type, const CGListenerBuilder& builder);
    void unregisterCGListenerBuilder(const std::string_view& ns, const std::string_view& type);
    std::unique_ptr<cg::CGListener> createCGListener(
        const std::string_view& nstype, cg::CGEngine&, const tinyxml2::XMLElement&);

    inline const SigTypeInfo* getSigTypeInfo(const SigType& sigType) const noexcept
    {
      auto itr = m_sigTypeMap.find(sigType);

      if (_likely(itr != m_sigTypeMap.end()))
        return itr->second.get();
      else
        return nullptr;
    }

    inline const SigTypeInfo* getSigTypeInfo(SigTypeID sigTypeId) const noexcept
    {
      assert(sigTypeId < m_sigTypeIdIndex.size());
      return m_sigTypeIdIndex[sigTypeId];
    }

    const std::vector<SigTypeInfo*>& getSigTypeInfoList() const {return m_sigTypeIdIndex;}

    template <typename TSig>
    void registerKdbTraits(KdbTraits::SchemaBuilderFnc schemaBuilder, KdbTraits::DataBuilderFnc dataBuilder)
    {
      if(TSig::TYPE_ID == 0)
      {
        std::cerr << "Trying to register KDB traits for unregistered signal type" << TSig::TYPE << std::endl;
        exit(1);
      }
      registerKdbTraits(TSig::TYPE_ID, schemaBuilder, dataBuilder);
    }

    void registerKdbTraits(const SigTypeID& sigTypeId, KdbTraits::SchemaBuilderFnc schemaBuilder, KdbTraits::DataBuilderFnc dataBuilder)
    {
      assert(sigTypeId < m_sigTypeIdIndex.size());
      SigTypeInfo* sigTypeInfo = m_sigTypeIdIndex[sigTypeId];
      if(!sigTypeInfo)
      {
        std::cerr <<"Trying to register KDB traits for unregisterred signal type (ID " << sigTypeId << ")" << std::endl;
        exit(1);
      }
      sigTypeInfo->kdbTraits = std::make_shared<KdbTraits>(schemaBuilder, dataBuilder);
    }

  private:
    std::unordered_map<std::string, NodeBuilder> m_nodeBuilders;
    std::unordered_map<SigType, std::unique_ptr<SigTypeInfo>> m_sigTypeMap;
    std::vector<SigTypeInfo*> m_sigTypeIdIndex;
    std::unordered_map<std::string, SymConverterBuilder> m_symConverterBuilders;
    std::unordered_map<std::string, TableLoader> m_tableLoaders;
    std::unordered_map<std::string, CGNodeBuilder> m_cgNodeBuilders;
    std::unordered_map<std::string, CGListenerBuilder> m_cgListenerBuilders;
  };

  //------------------------------------------------------------------------------------------------------------------//

  Registry& getRegistry();
  SigTypeID getNextSignalTypeId();

  //------------------------------------------------------------------------------------------------------------------//

#if 0
  class ScopedReg
  {
  public:
    ScopedReg(const std::string_view& ns, const std::string_view& type, const NodeBuilder& nodeBuilder);
    ScopedReg(const Symbology& from, const Symbology& to, const SymConverterBuilder&);
    ~ScopedReg();

  private:
    struct NodeTypeReg
    {
      std::stringst SymConverterBuilder&);
    ~ScopedReg();

  private:
    struct NodeTypeReg
    {
      std::string ns;
      std::string type;
    };

    struct SymConverterReg
    {
      Symbology from;
      Symbology to;
    };

    std::variant<NodeTypeReg, SymConverterReg> m_reg;
  };
#endif
  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define _PP_CAT(a, b) _PP_CAT_I(a, b)
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define _PP_CAT_I(a, b) _PP_CAT_II(~, a##b)
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define _PP_CAT_II(p, res) res
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define UNIQUE_NAME(base) _PP_CAT(base, __COUNTER__)

#ifdef MUSE2_AUTOREGISTER

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define REGISTER_NODE_TYPE(ns, type, builder)                                                                          \
  static bool UNIQUE_NAME(_nodeTypeReg_) __attribute__((unused)) = [] {                                                \
    ::muse2::getRegistry().registerNodeType(ns, type, builder);                                                        \
    return true;                                                                                                       \
  }();

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define REGISTER_SIGNAL_TYPE(clazz)                                                                                    \
  static_assert(::muse2::IsSignal_v<clazz>);                                                                           \
  const ::muse2::SigTypeID clazz::TYPE_ID = ::muse2::getNextSignalTypeId();                                            \
  static bool UNIQUE_NAME(_sigTypeReg_) __attribute__((unused)) = [] {                                                 \
    ::muse2::getRegistry().registerSignalType({                                                                        \
        clazz::TYPE,                                                                                                   \
        clazz::TYPE_ID,                                                                                                \
        clazz::DIMS,                                                                                                   \
        std::is_standard_layout_v<clazz>,                                                                              \
        std::is_trivially_copyable_v<clazz>,                                                                           \
        clazz::getSigSize,                                                                                             \
        clazz::prettyPrint,                                                                                            \
        clazz::csvPrint,                                                                                               \
        clazz::getCsvHeaders,                                                                                          \
    });                                                                                                                \
    return true;                                                                                                       \
  }();

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define REGISTER_SYM_CONVERTER(ns, type, builder)                                                                      \
  static bool UNIQUE_NAME(_symConvReg_) __attribute__((unused)) = [] {                                                 \
    ::muse2::getRegistry().registerSymConverterType(ns, type, builder);                                                \
    return true;                                                                                                       \
  }();

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define REGISTER_TABLE_LOADER(ns, type, function)                                                                      \
  static bool UNIQUE_NAME(_tableBuilderReg_) __attribute__((unused)) = [] {                                            \
    ::muse2::getRegistry().registerTableLoaderType(ns, type, function);                                                \
    return true;                                                                                                       \
  }();

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define REGISTER_CGNODE_BUILDER(ns, type, builder)                                                                     \
  static bool UNIQUE_NAME(_cgNodeBuilderReg_) __attribute__((unused)) = [] {                                           \
    ::muse2::getRegistry().registerCGNodeBuilder(ns, type, builder);                                                   \
    return true;                                                                                                       \
  }();

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define REGISTER_CGLISTENER_BUILDER(ns, type, builder)                                                                 \
  static bool UNIQUE_NAME(_cgListenerBuilderReg_) __attribute__((unused)) = [] {                                       \
    ::muse2::getRegistry().registerCGListenerBuilder(ns, type, builder);                                               \
    return true;                                                                                                       \
  }();

#else

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define REGISTER_NODE_TYPE(...) /* noop */
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define REGISTER_SIGNAL_TYPE(clazz) const SigTypeID clazz::TYPE_ID = 0;
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define REGISTER_SYM_CONVERTER(...)      /* noop */
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define REGISTER_TABLE_LOADER(...)       /* noop */
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define REGISTER_CGNODE_BUILDER(...)     /* noop */
// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define REGISTER_CGLISTENER_BUILDER(...) /* noop */

#endif // MUSE2_AUTOREGISTER

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define REGISTER_KDB_TRAITS(clazz, schemaBuilder, dataBuilder)                                        \
  static bool UNIQUE_NAME(_kdbTraitsReg_) __attribute__((unused)) = []{                              \
   ::muse2::getRegistry().registerKdbTraits<clazz>(schemaBuilder, dataBuilder);                      \
   return true;                                                                                      \
  }();
