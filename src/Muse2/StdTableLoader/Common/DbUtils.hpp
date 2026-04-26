#pragma once

#include <soci/soci.h>

namespace muse2
{
  class Table;

  Table rowsetToTable(const soci::rowset<soci::row>&);
} // namespace muse2