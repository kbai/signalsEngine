#include "FloatSignal.hpp"

#include <Muse2/Common/Engine.hpp>
#include <Muse2/Common/KdbTraits.hpp>
#include <Muse2/Common/Registry.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_SIGNAL_TYPE(FloatSignal);

  //------------------------------------------------------------------------------------------------------------------//

  void FloatSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const FloatSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    os << s.value;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void FloatSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    auto& s = reinterpret_cast<const FloatSignal&>(sig); // NOLINT(cppcoreguidelines-pro-type-reinterpret-cast)
    os << s.value;
  }

  //------------------------------------------------------------------------------------------------------------------//

#ifdef MUSE2_WITH_PARQUET

  namespace
  {
    std::shared_ptr<parquet::schema::GroupNode> floatSignalSchemaGenerator(const ParquetTraits::Config& config)
    {
      parquet::schema::NodeVector fields;

      if (config.printSignalName)
      {
        fields.push_back(parquet::schema::PrimitiveNode::Make(
            "SigName", parquet::Repetition::REQUIRED, parquet::Type::BYTE_ARRAY, parquet::ConvertedType::UTF8));
      }
      fields.push_back(parquet::schema::PrimitiveNode::Make(
          "Symbol", parquet::Repetition::REQUIRED, parquet::Type::BYTE_ARRAY, parquet::ConvertedType::UTF8));
      fields.push_back(parquet::schema::PrimitiveNode::Make(
          "SigTime", parquet::Repetition::REQUIRED, parquet::Type::INT64, parquet::ConvertedType::INT_64));
      fields.push_back(parquet::schema::PrimitiveNode::Make(
          "Value", parquet::Repetition::REQUIRED, parquet::Type::DOUBLE, parquet::ConvertedType::NONE));

      return std::static_pointer_cast<parquet::schema::GroupNode>(
          parquet::schema::GroupNode::Make("schema", parquet::Repetition::REQUIRED, fields));
    }

    bool floatSignalParquetWriter(const ParquetTraits::Config& config, parquet::StreamWriter& stream,
        const SymbolTable& symbolTable, const SigName& name, SymbolVenueIndex symbolVenueIndex, const SigHeader& sig)
    {
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      const auto& signal = reinterpret_cast<const FloatSignal&>(sig);
      const auto symbolIndex = symbolTable.toSymbolIndex(symbolVenueIndex);

      if (config.printSignalName)
      {
        stream << name.str;
      }
      stream << symbolTable.getSymbol(symbolIndex).str;
      stream << signal.h.time.time_since_epoch().count();
      stream << signal.value;

      return true;
    }
  } // namespace

  REGISTER_PARQUET_TRAITS(FloatSignal, floatSignalSchemaGenerator, floatSignalParquetWriter);

#endif // MUSE2_WITH_PARQUET

  //------------------------------------------------------------------------------------------------------------------//

  namespace
  {
    void defineKdbSchema(kdbtraits::SchemaBuilder& builder) { builder.addFloat("value"); }

    bool writeSignal(kdbtraits::Buffer& buffer, const SigHeader& sig)
    {
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      const auto& signal = reinterpret_cast<const FloatSignal&>(sig);
      buffer.addFloat(signal.value);
      return true;
    }

    REGISTER_KDB_TRAITS(FloatSignal, defineKdbSchema, writeSignal);
  } // namespace

  //------------------------------------------------------------------------------------------------------------------//

} // end namespace muse2::comp
