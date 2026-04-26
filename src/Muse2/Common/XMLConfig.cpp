#include "XMLConfig.hpp"

#include "Exception.hpp"
#include "Package.hpp"

namespace muse2
{

  //------------------------------------------------------------------------------------------------------------------//

  const XMLConfig::DocUserData& XMLConfig::getDocData(const tinyxml2::XMLDocument& doc) noexcept
  {
    auto p = reinterpret_cast<DocUserData*>(const_cast<tinyxml2::XMLDocument&>(doc).GetUserData()); // NOLINT
    assert(p);
    return *p;
  }

  //------------------------------------------------------------------------------------------------------------------//

  const XMLConfig::DocUserData& XMLConfig::getDocData(const tinyxml2::XMLElement& elem) noexcept
  {
    return getDocData(*elem.GetDocument());
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& XMLConfig::errorPrefix(std::ostream& ss, const tinyxml2::XMLElement& elem)
  {
    auto docData = getDocData(elem);
    ss << docData.fileName << ':' << elem.GetLineNum() << ": ";
    return ss;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& XMLConfig::errorPrefix(std::ostream& ss, const tinyxml2::XMLElement* elemPtr)
  {
    if (elemPtr)
    {
      auto docData = getDocData(*elemPtr);
      ss << docData.fileName << ':' << elemPtr->GetLineNum() << ": ";
    }

    return ss;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& XMLConfig::errorPrefix(
      std::ostream& ss, const tinyxml2::XMLElement& elem, const tinyxml2::XMLAttribute& attr)
  {
    auto docData = getDocData(elem);
    ss << docData.fileName << ':' << attr.GetLineNum() << ": ";
    return ss;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& XMLConfig::errorPrefix(
      std::ostream& ss, const tinyxml2::XMLElement* elemPtr, const tinyxml2::XMLAttribute* attrPtr)
  {
    if (elemPtr)
    {
      auto docData = getDocData(*elemPtr);
      ss << docData.fileName;

      if (attrPtr)
        ss << ':' << attrPtr->GetLineNum();

      ss << ": ";
    }

    return ss;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::filesystem::path XMLConfig::resolve(const std::filesystem::path& path, const tinyxml2::XMLElement* elemPtr)
  {
    if (path.is_absolute())
    {
      return path;
    }
    else
    {
      std::vector<std::filesystem::path> elemStack;

      for (auto itr = path.begin(); itr != path.end(); ++itr)
      {
        auto& p = *itr;

        if (p == ".")
        {
          continue;
        }
        else if (p == "..")
        {
          if (elemStack.empty())
            elemStack.push_back(p);
          else
            elemStack.pop_back();
        }
        else if (itr == path.begin() && elemPtr && p == "~")
        {
          for (auto& i : getHomeDir())
            elemStack.push_back(i);
        }
        else if (itr == path.begin() && elemPtr && p == "@")
        {
          auto& configDir = getDocData(*elemPtr).configDir;
          for (auto& i : configDir)
            elemStack.push_back(i);
        }
        else if (itr == path.begin() && p == "@@")
        {
          for (auto& i : getPackageDir())
            elemStack.push_back(i);
        }
        else
        {
          elemStack.push_back(p);
        }
      }

      std::filesystem::path resPath;

      for (auto& p : elemStack)
        resPath /= p;

      return resPath;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void XMLConfig::markProcessed(const tinyxml2::XMLElement* elemPtr)
  {
    if (!elemPtr)
      return;

    auto& elem = const_cast<tinyxml2::XMLElement&>(*elemPtr); // NOLINT: treat UserData as mutable

    auto userData = reinterpret_cast<ElemUserData*>(elem.GetUserData()); // NOLINT

    if (!userData)
      elem.SetUserData(new ElemUserData); // NOLINT(cppcoreguidelines-owning-memory)
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::string XMLConfig::getElementNameWithoutNamespace(const tinyxml2::XMLElement& elem)
  {
    std::string nsName = elem.Name();

    auto pos = nsName.rfind(':');

    if (pos == std::string_view::npos)
      return nsName;
    else if (pos < nsName.size() - 1)
      return nsName.substr(pos + 1);
    else
      THROW_CONFIG_EX_XML("Invalid element name - ':' must not be the last character.", elem);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void XMLConfig::markProcessedRecursive(const tinyxml2::XMLElement* elemPtr)
  {
    if (!elemPtr)
      return;

    auto& elem = const_cast<tinyxml2::XMLElement&>(*elemPtr); // NOLINT: treat UserData as mutable

    auto userData = reinterpret_cast<ElemUserData*>(elem.GetUserData()); // NOLINT

    if (!userData)
      elem.SetUserData(new ElemUserData); // NOLINT(cppcoreguidelines-owning-memory)

    struct Visitor : public tinyxml2::XMLVisitor
    {
      bool VisitEnter(const tinyxml2::XMLElement& elem, const tinyxml2::XMLAttribute* attr) final
      {
        if (elem.Name()[0] == '_')
          return false;

        markProcessed(&elem);

        for (; attr; attr = attr->Next())
          markProcessed(&elem, attr->Name());

        return true;
      }
    };

    Visitor visitor;
    elem.Accept(&visitor);
  }

  //------------------------------------------------------------------------------------------------------------------//

  void XMLConfig::markProcessed(const tinyxml2::XMLElement* elemPtr, const std::string_view& attr)
  {
    if (!elemPtr)
      return;

    auto& elem = const_cast<tinyxml2::XMLElement&>(*elemPtr); // NOLINT: treat UserData as mutable

    auto userData = reinterpret_cast<ElemUserData*>(elem.GetUserData()); // NOLINT

    if (!userData)
    {
      userData = new ElemUserData; // NOLINT
      elem.SetUserData(userData);
    }

    userData->insert(std::string(attr.data(), attr.size()));
  }

  //------------------------------------------------------------------------------------------------------------------//

  void XMLConfig::checkForUnprocessed() const
  {
    struct Visitor : public tinyxml2::XMLVisitor
    {
      explicit Visitor(const std::string& fileName)
      {
        errorMsg << "The following configuration items were not used from " << fileName << ":\n";
      }

      bool VisitEnter(const tinyxml2::XMLElement& elem, const tinyxml2::XMLAttribute* attr) final
      {
        if (elem.Name()[0] == '_')
          return false;

        auto elemDataPtr = reinterpret_cast<const ElemUserData*>(elem.GetUserData()); // NOLINT

        if (elemDataPtr)
        {
          for (; attr; attr = attr->Next())
          {
            if (attr->Name()[0] == '_')
              continue;

            if (elemDataPtr->find(attr->Name()) == elemDataPtr->end())
            {
              foundUnprocessed = true;
              errorMsg << "    line " << attr->GetLineNum() << ": attribute " << attr->Name() << "='" << attr->Value()
                       << "'\n";
            }
          }
        }
        else
        {
          foundUnprocessed = true;
          errorMsg << "    line " << elem.GetLineNum() << ": element <" << elem.Name() << ">\n";
        }

        return true;
      }

      bool foundUnprocessed = false;
      std::stringstream errorMsg;
    };

    Visitor visitor(reinterpret_cast<DocUserData*>(document.GetUserData())->fileName); // NOLINT
    document.Accept(&visitor);

    if (visitor.foundUnprocessed)
      throw ConfigException(visitor.errorMsg.str());
  }

  //------------------------------------------------------------------------------------------------------------------//

  XMLConfig::XMLConfig(const char* xml)
  {
    if (document.Parse(xml) != tinyxml2::XML_SUCCESS)
    {
      std::stringstream ss;
      ss << "Could not parse XML: " << document.ErrorStr();
      throw ConfigException(ss.str());
    }

    if (!document.RootElement())
      throw ConfigException("Empty configuration.");

    document.SetUserData(new DocUserData{"[XML]", {}}); // NOLINT(cppcoreguidelines-owning-memory)
  }

  //------------------------------------------------------------------------------------------------------------------//

  XMLConfig::XMLConfig(const std::filesystem::path& fileName)
  {
    auto filePath = std::filesystem::absolute(fileName);

    if (document.LoadFile(filePath.c_str()) != tinyxml2::XML_SUCCESS)
    {
      THROW_CONFIG_EX(
          STACK_MSG("Could not load configuration file '" << filePath.string() << "'.", document.ErrorStr()));
    }

    if (!document.RootElement())
    {
      std::stringstream ss;
      ss << "Empty configuration file '" << filePath.string() << "'.";
      throw ConfigException(ss.str());
    }

    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    document.SetUserData(new DocUserData{fileName.string(), filePath.parent_path()});
  }

  //------------------------------------------------------------------------------------------------------------------//

  XMLConfig::~XMLConfig()
  {
    struct Visitor : public tinyxml2::XMLVisitor
    {
      bool VisitEnter(const tinyxml2::XMLDocument& doc) final
      {
        if (doc.GetUserData())
        {
          delete reinterpret_cast<DocUserData*>(doc.GetUserData());     // NOLINT
          const_cast<tinyxml2::XMLDocument&>(doc).SetUserData(nullptr); // NOLINT: treat UserData as mutable
        }

        return true;
      }

      bool VisitEnter(const tinyxml2::XMLElement& elem, const tinyxml2::XMLAttribute*) final
      {
        if (elem.GetUserData())
        {
          delete reinterpret_cast<ElemUserData*>(elem.GetUserData());   // NOLINT
          const_cast<tinyxml2::XMLElement&>(elem).SetUserData(nullptr); // NOLINT: treat UserData as mutable
        }

        return true;
      }
    };

    Visitor visitor;
    document.Accept(&visitor);
  }

  //------------------------------------------------------------------------------------------------------------------//

#if 0
  void XMLConfig::parseAttribute(const tinyxml2::XMLElement& elem, const char* attrName, TableSpec& tableSpec,
      const std::vector<Table::ColumnType>& expectedColumnTypes)
  {
    auto attrPtr = elem.FindAttribute(attrName);

    if (attrPtr)
      markProcessed(&elem, attrName);

    if (!attrPtr || !attrPtr->Value())
    {
      THROW_CONFIG_EX_XML("Missing required attribute '" << attrName << "'.", elem);
    }

    auto tableSpecStr = attrPtr->Value();

    try
    {
      tableSpec = parseTableSpec(tableSpecStr, expectedColumnTypes);
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX_XML(ex, "Invalid table spec '" << tableSpecStr << "'.", elem);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool XMLConfig::parseAttribute(const tinyxml2::XMLElement& elem, const char* attrName, TableSpec& tableSpec,
      const TableSpec& defaultTableSpec, const std::vector<Table::ColumnType>& expectedColumnTypes)
  {
    auto attrPtr = elem.FindAttribute(attrName);

    if (attrPtr)
      markProcessed(&elem, attrName);

    if (!attrPtr || !attrPtr->Value())
    {
      tableSpec = defaultTableSpec;
      return false;
    }

    auto tableSpecStr = attrPtr->Value();

    try
    {
      tableSpec = parseTableSpec(tableSpecStr, expectedColumnTypes);
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX_XML(ex, "Invalid table spec '" << tableSpecStr << "'.", elem);
    }

    return true;
  }
#endif
  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
