#pragma once

#include "DateTime.hpp"
#include "Exception.hpp"
#include "Table.hpp"

#include <Muse2/Util/String.hpp>

#include <boost/lexical_cast.hpp>
#include <tinyxml2.h>

#include <iostream>
#include <set>
#include <sstream>

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define LOG4CXX_FATAL_XML(logger, message, elem)                                                                       \
  {                                                                                                                    \
    if ((logger)->isFatalEnabled())                                                                                    \
    {                                                                                                                  \
      ::log4cxx::helpers::MessageBuffer oss_;                                                                          \
      (logger)->forcedLog(::log4cxx::Level::getFatal(),                                                                \
          oss_.str(::muse2::XMLConfig::errorPrefix(oss_, (elem)) << ": " << message), LOG4CXX_LOCATION); /* NOLINT */  \
    }                                                                                                                  \
  }

// NOLINTNEXTLINE(cppcor                                                                       \
  }

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define LOG4CXX_ERROR_XML(logger, message, elem)                                                                       \
  {                                                                                                                    \
    if ((logger)->isErrorEnabled())                                                                                    \
    {                                                                                                                  \
      ::log4cxx::helpers::MessageBuffer oss_;                                                                          \
      (logger)->forcedLog(::log4cxx::Level::getError(),                                                                \
          oss_.str(::muse2::XMLConfig::errorPrefix(oss_, (elem)) << ": " << message), LOG4CXX_LOCATION); /* NOLINT */  \
    }                                                                                                                  \
  }

// NOLINTNEXTLINE(cppc                                                                         \
  }

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define LOG4CXX_WARN_XML(logger, message, elem)                                                                        \
  {                                                                                                                    \
    if ((logger)->isWarnEnabled())                                                                                     \
    {                                                                                                                  \
      ::log4cxx::helpers::MessageBuffer oss_;                                                                          \
      (logger)->forcedLog(::log4cxx::Level::getWarn(),                                                                 \
          oss_.str(::muse2::XMLConfig::errorPrefix(oss_, (elem)) << ": " << message), LOG4CXX_LOCATION); /* NOLINT */  \
    }                                                                                                                  \
  }

// NOLINTNEXTLINE(cp                                                                           \
  }

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define LOG4CXX_INFO_XML(logger, message, elem)                                                                        \
  {                                                                                                 \
  {                                                                                                                    \
    if ((logger)->isWarnEnabled())                                                                                     \
    {                                                                                                                  \
      ::log4cxx::helpers::MessageBuffer oss_;                                                                          \
      (logger)->forcedLog(::log4cxx::Level::getInfo(),                                                                 \
          oss_.str(::muse2::XMLConfig::errorPrefix(oss_, (elem)) << ": " << message), LOG4CXX_LOCATION); /* NOLINT */  \
    }                                                                                                                  \
  }

namespace muse2
{
                                                                             \
  }

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  using util::FormatMap;

  //------------------------------------------------------------------------------------------------------------------//

  class XMLConfig
  {
  public:
    struct DocUserData
    {
      std::string fileName;
      std::filesystem::path configDir;
    };

    //----------------------------------------------------------------------------------------------------------------//

    /**
     * @brief Retrieve @ref DocUserData associated with this XML document.
     * @param doc
     * @return @ref DocUserData.
     */
    static const DocUserData& getDocData(const tinyxml2::XMLDocument& doc) noexcept;

    /**
     * @brief Retrieve @ref DocUserData associated wst tinyxml2::XMLDocument& doc) noexcept;

    /**
     * @brief Retrieve @ref DocUserData associated with this XML document.
     * @param elem
     * @return @ref DocUserData.
     */
    static const DocUserData& getDocData(const tinyxml2::XMLElement& elem) noexcept;

    //----------------------------------------------------------------------------------------------------------------//

    /**
     * @brief Resolve the path by expanding placeholders.
     * @param path
     * @param elemPtr
     * @return Resolved path.
     */
    static std::filesystem::path resolve(
        const std::filesystem::path& path, const tinyxml2::XMLElement* elemPtr = nullptr);

    //----------------------------------------------------------------------------------------------------------------//

    static std::ostream& errorPrefix(std::ostream& ss, const tinyxml2::XMLElement& elem);
    static std::ostream& errorPrefix(std::ostream& ss, const tinyxml2::XMLElement* elemPtr);
    static std::ostream& errorPrefix(
        std::ostream& ss, const tinyxml2::XMLElement& elem, const tinyxml2::XMLAttribute& attr);
    static std::ostream& errorPrefix(
        std::ostream& ss, const tinyxml2::XMLElement* elemPtr, const tinyxml2::XMLAttribute* attrPtr);

    //----------------------------------------------------------------------------------------------------------------//

    /**
     * @brief Marks the XML element as processed.
     * @param elemPtr
     */
    static void markProcessed(const tinyxml2::XMLElement* elemPtr);
    /**
     * @brief Marks the specified XML element and its descendants as processed.
     * @param elemPtr
     */
    static void markProcessedRecursive(const tinyxml2::XMLElement* elemPtr);

    /**
     * @brief Marks the specified attribute as processed.
     * @param elemPtr
     * @param attr
     */
    static void markProcessed(const tinyxml2::XMLElement* elemPtr, const std::string_view& attr);

    /**
     * @brief Returns the name of the element without namespace.
     * @param elem
     * @return name of the element without namespace.
     */
    static std::string getElementNameWithoutNamespace(const tinyxml2::XMLElement& elem);

    //----------------------------------------------------------------------------------------------------------------//

    /**
     * @brief Extracts an XML attribute with the specified name and parent element and converts to the specified type.
     *
     * Throws @ref ConfigException if attribute is not present or is empty.
     * Type conversion is done using <code>boost::lexical_cast</code>.
     *
     * The attribute is marked as processed.
     *
     * @tparam T The type to convert to.
     * @param elem The parent element.
     * @param attrName Attribute name.
     * @param val The output value.
     * @throws @ref ConfigException if attribute is not present or is empty or cannot be parsed.
     */
    template <typename T>
    static void parseAttribute(const tinyxml2::XMLElement& elem, const char* attrName, T& val)
    {
      auto attrPtr = elem.FindAttribute(attrName);

      if (attrPtr)
        markProcessed(&elem, attrName);

      if (!attrPtr || !attrPtr->Value())
      {
        THROW_CONFIG_EX_XML("Missing required attribute '" << attrName << "'.", elem);
      }

      try
      {
        val = parseAttributeValue<T>(elem, attrPtr->Value());
      }
      catch (const std::exception& ex)
      {
        RETHROW_CONFIG_EX_XML(ex, "Invalid value of attribute '" << attrName << "'.", elem, *attrPtr);
      }
    }

    //----------------------------------------------------------------------------------------------------------------//

    /**
     * @brief Extracts an XML attribute with the specified name and parent element and converts to the specified type.
     *
     * Return the specified default value if the attribute is not present or is empty.
     * Type conversion is done using <code>boost::lexical_cast</code>.
     *
     * The attribute is marked as processed.
     *
     * @tparam T The type to convert to.
     * @param elem The parent element.
     * @param attrName The attribute name.
     * @param val The output value.
     * @param defaultVal The default value.
     * @return <code>true</code> if the value was successfully parsed or <code>false</code> if default values was used.
     * @throws @ref ConfigException if the value cannot be parsed.
     */
    template <typename T>
    static bool parseAttribute(const tinyxml2::XMLElement& elem, const char* attrName, T& val, const T& defaultVal)
    {
      auto attrPtr = elem.FindAttribute(attrName);

      if (attrPtr)
        markProcessed(&elem, attrName);

      if (!attrPtr || !attrPtr->Value())
      {
        val = defaultVal;
        return false;
      }

      try
      {
        val = parseAttributeValue<T>(elem, attrPtr->Value());
      }
      catch (const std::exception& ex)
      {
        RETHROW_CONFIG_EX_XML(ex, "Invalid value of attribute '" << attrName << "'.", elem, *attrPtr);
      }

      return true;
    }

    //----------------------------------------------------------------------------------------------------------------//

    /**
     * @brief Extracts an XML attribute with the specified name and parent element and converts to the specified type.
     *
     * Throws @ref ConfigException if attribute is not present or is empty.
     * Type conversion is done using <code>boost::lexical_cast</code>.
     *
     * The attribute is marked as processed.
     *
     * @tparam T The type to convert to.
     * @param elem The parent element.
     * @param attrName Attribute name.
     * @param val The output value.
     * @param formatMap Format map.
     * @throws @ref ConfigException if attribute is not present or is empty or cannot be parsed.
     */
    template <typename T>
    static void parseFormatAttribute(
        const tinyxml2::XMLElement& elem, const char* attrName, T& val, const FormatMap& formatMap)
    {
      auto attrPtr = elem.FindAttribute(attrName);

      if (attrPtr)
        markProcessed(&elem, attrName);

      if (!attrPtr || !attrPtr->Value())
        THROW_CONFIG_EX_XML("Missing required attribute '" << attrName << "'.", elem);

      try
      {
        auto strVal = util::expandFormatString(attrPtr->Value(), formatMap);
        val = parseAttributeValue<T>(elem, strVal);
      }
      catch (const std::exception& ex)
      {
        RETHROW_CONFIG_EX_XML(ex, "Invalid value of attribute '" << attrName << "'.", elem, *attrPtr);
      }
    }

    //----------------------------------------------------------------------------------------------------------------//

    /**
     * @brief Extracts an XML attribute with the specified name and parent element and converts to the specified type.
     *
     * Return the specified default value if the attribute is not present or is empty.
     * Type conversion is done using <code>boost::lexical_cast</code>.
     *
     * The attribute is marked as processed.
     *
     * @tparam T The type to convert to.
     * @param elem The parent element.
     * @param attrName The attribute name.
     * @param val The output value.
     * @param defaultVal The default value.
     * @param formatMap The format map.
     * @return <code>true</code> if the value was successfully parsed or <code>false</code> if default values was used.
     * @throws @ref ConfigException if the value cannot be parsed.
     */
    template <typename T>
    static bool parseFormatAttribute(
        const tinyxml2::XMLElement& elem, const char* attrName, T& val, const T& defaultVal, const FormatMap& formatMap)
    {
      auto attrPtr = elem.FindAttribute(attrName);

      if (attrPtr)
        markProcessed(&elem, attrName);

      if (!attrPtr || !attrPtr->Value())
      {
        val = defaultVal;
        return false;
      }

      try
      {
        auto strVal = util::expandFormatString(attrPtr->Value(), formatMap);
        val = parseAttributeValue<T>(elem, strVal);
      }
      catch (const std::exception& ex)
      {
        RETHROW_CONFIG_EX_XML(ex, "Invalid value of attribute '" << attrName << "'.", elem, *attrPtr);
      }

      return true;
    }

    //----------------------------------------------------------------------------------------------------------------//

    /**
     * @brief Extracts an XML attribute with the specified name and parent element and converts to the specified enum
     * type.
     *
     * Throws an instance of @p TException if attribute is not present or is empty or cannot be parsed.
     *
     * The attribute is marked as processed.
     *
     * @tparam TEnum The enum type.
     * @tparam TException The type of exception to throw in case of error.
     * @param elem The parent element.
     * @param attrName The attribute name.
     * @param valueMap The enum value-name mappings.
     * @param value The output value.
     * @throws An instance of @p TException if attribute is not present or is empty or cannot be parsed.
     */
    template <typename TEnum>
    static void parseEnumAttribute(const tinyxml2::XMLElement& elem, const char* attrName,
        const std::vector<std::tuple<TEnum, std::string>>& valueMap, TEnum& value)
    {
      static_assert(std::is_enum_v<TEnum>);

      auto attrPtr = elem.FindAttribute(attrName);

      if (attrPtr)
        markProcessed(&elem, attrName);

      if (!attrPtr || !attrPtr->Value())
      {
        THROW_CONFIG_EX_XML("Missing required attribute '" << attrName << "'.", elem);
      }

      auto strVal = attrPtr->Value();

      auto itr = std::find_if(valueMap.begin(), valueMap.end(), [&](auto& t) { return std::get<1>(t) == strVal; });

      if (itr == valueMap.end())
      {
        auto possibleValuesStr = util::joinStrings(valueMap, ", ", [](auto& t) { return std::get<1>(t); });

        THROW_CONFIG_EX_XML(
            "Invalid value of attribute '" << attrName << "' (possible values: " << possibleValuesStr << ").", elem,
            *attrPtr);
      }

      value = std::get<0>(*itr);
    }

    //----------------------------------------------------------------------------------------------------------------//

    /**
     * @brief Extracts an XML attribute given its name and parent element and converts to the specified enum type.
     *
     * Returns the specified default if the attribute is not present or is empty.
     *
     * The attribute is marked as processed.
     *
     * @tparam TEnum The enum type.
     * @tparam TException The exception type to throw in case of error.
     * @param elem The parent element.
     * @param attrName The attribute name.
     * @param valueMap The enum value-name mappings.
     * @param value The output value.
     * @param defaultValue The default value.
     * @return <code>true</code> if the value was successfully parsed or <code>false</code> if default values was used.
     * @throws An instance of @ref ConfigException is the attribute cannot be parsed.
     */
    template <typename TEnum>
    static bool parseEnumAttribute(const tinyxml2::XMLElement& elem, const char* attrName,
        const std::vector<std::tuple<TEnum, std::string>>& valueMap, TEnum& value, const TEnum& defaultValue)
    {
      static_assert(std::is_enum_v<TEnum>);

      auto attrPtr = elem.FindAttribute(attrName);

      if (attrPtr)
        markProcessed(&elem, attrName);

      if (!attrPtr || !attrPtr->Value())
      {
        value = defaultValue;
        return false;
      }

      auto strVal = attrPtr->Value();

      auto itr = std::find_if(valueMap.begin(), valueMap.end(), [&](auto& t) { return std::get<1>(t) == strVal; });

      if (itr == valueMap.end())
      {
        auto possibleValuesStr = util::joinStrings(valueMap, ", ", [](auto& t) { return std::get<1>(t); });

        THROW_CONFIG_EX_XML(
            "Invalid value of attribute '" << attrName << "' (possible values: " << possibleValuesStr << ").", elem,
            *attrPtr);
      }

      value = std::get<0>(*itr);

      return true;
    }

    //----------------------------------------------------------------------------------------------------------------//

    /**
     * List parsing options.
     */
    enum ListParsingOptions : uint8_t
    {
      OPT_REQUIRED = 0b00000001,
      OPT_NO_ERROR_ON_DUP_CONFIG = 0b00000010
    };

    //----------------------------------------------------------------------------------------------------------------//

    /**
     * @brief Returns a list of values specified in-line in the XML element or in a file referenced in the element,
     * converted to the specified type.
     *
     * Values can be specified in-line in the element:
     *   \<Element\>AAPL,MSFT,AMZN\</Element\>
     * or read from a file referenced in the element:
     *   \<Element File='file.csv:Symbol'/\>
     *
     * File attribute can be used to extract a particular column from a CSV file. See TBD for details.
     *
     * @tparam T The type to convert the values to.
     * @tparam CheckUnique A boolean prescribing whether to check elements for uniqueness.
     * @tparam TException The type of exception to throw in case of error.
     * @param elem The XML element to examine.
     * @param tableSource The table getter.
     * @param opts Options (see @ref ListParsingOptions).
     * @param tableAttr The name of the table reference attribute.
     * @return A vector of parsed values.
     * @throws @ref ConfigException in case of error.
     */
    template <typename T, bool CheckUnique = false>
    static std::vector<T> parseListConfig(
        const tinyxml2::XMLElement& elem, TableSource& tableSource, uint8_t opts = 0, const char* tableAttr = "Table")
    {
      markProcessed(&elem);

      std::vector<T> result;

      // Parse inline values if any
      auto str = elem.GetText();
      if (str)
      {
        try
        {
          const auto& v = util::splitString<T>(str, ",", true, false);
          result.insert(result.end(), v.begin(), v.end());
        }
        catch (const std::exception& ex)
        {
          THROW_CONFIG_EX_XML(ex.what(), elem);
        }
      }

      auto tableSpecStr = elem.Attribute(tableAttr);
      XMLConfig::markProcessed(&elem, tableAttr);

      if (tableSpecStr)
      {
        TableSpec tableSpec;

        try
        {
          tableSpec = parseTableSpec(tableSpecStr);
          tableSource.getTable(tableSpec.tableName).iterate<Table::Typelist<T>>(tableSpec, [&](auto& row) {
            result.emplace_back(std::get<0>(row));
          });
        }
        catch (const std::exception& ex)
        {
          RETHROW_CONFIG_EX_XML(ex, "Error getting list from table '" << tableSpec.tableName << "'.", elem);
        }
      }

      if ((opts & OPT_REQUIRED) && result.empty())
      {
        THROW_CONFIG_EX_XML("Element <" << elem.Name() << "> must have at least one value.", elem);
      }

      if constexpr (CheckUnique)
      {
        if (!result.empty())
        {
          for (auto i = result.begin(); i != result.end() - 1; ++i)
          {
            for (auto j = i + 1; j != result.end(); ++j)
            {
              if (*i == *j)
              {
                THROW_CONFIG_EX_XML("Duplicate element '" << *i << "'.", elem);
              }
            }
          }
        }
      }

      return result; // NOLINT(readability-misleading-indentation)
    }

    //----------------------------------------------------------------------------------------------------------------//

    /**
     * @brief Returns a list of values specified in-line in the XML element or in a file referenced in the element,
     * converted to the specified type.
     *
     * @tparam T The type to convert elements to.
     * @tparam CheckUnique A boolean prescribing whether to check elements for uniqueness.
     * @tparam TException The type of exeption to throw in case of error.
     * @param parentElem The parent element.
     * @param elemName The name of the element of interest.
     * @param tableSource The table getter.
     * @param opts Paring options (see @ref ListParsingOptions).
     * @param tableAttr The name of the table reference attribute.
     * @return A vector of parsed values.
     * @throws An instance of @p TEexception in case of error.
     */
    template <typename T, bool CheckUnique = false>
    static std::vector<T> parseListConfig(const tinyxml2::XMLElement& parentElem, const std::string_view& elemName,
        TableSource& tableSource, uint8_t opts = 0, const char* tableAttr = "Table")
    {
      const auto elemPtr = parentElem.FirstChildElement(elemName.data());
      if (!elemPtr)
      {
        if (opts & OPT_REQUIRED)
        {
          THROW_CONFIG_EX_XML("Missing element <" << elemName << ">.", parentElem);
        }

        return std::vector<T>();
      }

      if (!(opts & OPT_NO_ERROR_ON_DUP_CONFIG))
      {
        const auto dupElemPtr = elemPtr->NextSiblingElement(elemName.data());
        if (dupElemPtr)
        {
          THROW_CONFIG_EX_XML("Duplicate element <" << elemName << ">.", *dupElemPtr);
        }
      }

      return parseListConfig<T, CheckUnique>(*elemPtr, tableSource, opts, tableAttr);
    }

    //----------------------------------------------------------------------------------------------------------------//

    /**
     * @brief Converts comma separated list from XML attribute to set of bit flags
     *
   
    /**
     * @brief Converts comma separated list from XML attribute to set of bit flags
     *
     *
     * The attribute is marked as processed.
     *
     * @tparam Int The integer type.
     * @param elem The parent element.
     * @param attrName The attribute name.
     * @param flagMap The name-to-bitValue mappings.
     * @param value The output value.
     * @param defaultValue The default value which will be used if attribute is not provided
     * @throws An instance of ConfigException if attribute cannot be parsed or have unexpected entry.
     */
    template <typename Int>
    static bool parseFlagSetAttribute(const tinyxml2::XMLElement& elem, const char* attrName,
        const std::vector<std::tuple<std::string, Int>>& flagMap, Int& value, const Int& defaultValue)
    {
      static_assert(std::is_integral_v<Int>);

      auto attrPtr = elem.FindAttribute(attrName);

      if (attrPtr)
        markProcessed(&elem, attrName);

      if (!attrPtr || !attrPtr->Value())
      {
        value = defaultValue;
        return false;
      }

      auto strVal = attrPtr->Value();
      const auto& listVal = util::splitString(strVal, ",", true, false);
      if (listVal.empty())
      {
        value = defaultValue;
        return false;
      }

      auto res{value};
      for (const auto& val : listVal)
      {
        bool isKnown = false;
        for (const auto& flagEntry : flagMap)
        {
          if (std::get<std::string>(flagEntry) == val)
          {
            res |= std::get<Int>(flagEntry); // NOLINT(hicpp-signed-bitwise)
            isKnown = true;
          }
        }
        if (!isKnown)
        {
          auto possibleValuesStr = util::joinStrings(flagMap, ", ", [](auto& f) { return std::get<std::string>(f); });

          THROW_CONFIG_EX_XML("Unknown flag value in attribute '"
                  << attrName << ": '" << val << "' (expected values: " << possibleValuesStr << ").",
              elem);
        }
      }
      if (res != value)
        value = res;
      return true;
    }

    //----------------------------------------------------------------------------------------------------------------//

    tinyxml2::XMLDocument document;

    //----------------------------------------------------------------------------------------------------------------//

    XMLConfig(const char* xml);                       // NOLINT(google-explicit-constructor)
    XMLConfig(const std::filesystem::path& fileName); // NOLINT(google-explicit-constructor)
    XMLConfig(const XMLConfig&) = delete;
    XMLConfig(XMLConfig&&) = delete;
    ~XMLConfig();

    XMLConfig& operator=(const XMLConfig&) = delete;
    XMLConfig& operator=(XMLConfig&&) = delete;

    /**
     * @brief Checks the XML element and its descendants for unprocessed elements and attributes and throws
     *  a @ref ConfigException if it finds any.
     *
     */
    void checkForUnprocessed() const;

    /**
     * @brief Returns a file name from which this XML document was parsed.
     * @return
     */
    const std::string& getFileName() const { return getDocData(document).fileName; }

  private:
    //----------------------------------------------------------------------------------------------------------------//

    using ElemUserData = std::set<std::string>;

    //----------------------------------------------------------------------------------------------------------------//

    template <typename T>
    static T parseAttributeValue(const tinyxml2::XMLElement& elem, const std::string_view& strVal)
    {
      if constexpr (std::is_same_v<T, bool>)
      {
        return util::parseBool(strVal);
      }
      else
      {
        auto expanded = util::expandEnvVars(strVal);
        auto val = boost::lexical_cast<T>(expanded);

        if constexpr (std::is_same_v<T, std::filesystem::path>)
          val = resolve(val, &elem);

        return val;
      }
    }

    //----------------------------------------------------------------------------------------------------------------//
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
     