#pragma once

#include <vector>
#include <string>
#include <functional>
#include <variant>
#include <vector>
#include <stdint.h>

namespace muse2::csv
{
  //------------------------------------------------------------------------------------------------------------------//

  enum class Types
  {
    CSTR,
    CSTR_STRIP_SUFFIX,
    INT32,
    UINT32,
    DOUBLE
  };

  using Value = std::variant<const char *, int32_t, uint32_t, double>;
  using ValueCallback = std::function<void(const std::vector<Value> &)>;

  void tokenize(char *str, char sep, const std::function<void(char *)> &f);

  /**
   * Parses CSV file and calls back with a vector of parsed values once per line
   * (ignoring comments and empty lines).
   *
   * @param fileName
   * @param colNamesPtr
   * @param colIndicesPtr
   * @param colTypes
   * @param cb
   */
  void parseFile(const std::string_view &fileName, std::vector<std::string> *colNamesPtr,
                 std::vector<uint32_t> *colIndicesPtr, std::vector<Types> colTypes, const ValueCallback &cb);
  void parseFile(const std::string_view &fileSpec, std::vector<Types> colTypes, const ValueCallback &cb);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::csv
