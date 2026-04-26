#pragma once

#include <Muse2/Util/ArithmeticTypeWrapper.hpp>

#include <cstdint>
#include <limits>
#include <list>

namespace muse2::cg
{
  //------------------------------------------------------------------------------------------------------------------//

  using EvalSeq = uint64_t;
  constexpr EvalSeq INVALID_EVAL_SEQ = std::numeric_limits<EvalSeq>::max();

  struct NodePositionTraits
  {
    using ValueType = uint16_t;
    static constexpr ValueType UNDEFINED_VALUE = std::numeric_limits<ValueType>::max();
  };

  using NodePosition = muse2::util::ArithmeticTypeWrapper<NodePositionTraits>;

  struct GroupPositionTraits
  {
    using ValueType = uint16_t;
    static constexpr ValueType UNDEFINED_VALUE = std::numeric_limits<ValueType>::max();
  };

  using GroupPosition = muse2::util::ArithmeticTypeWrapper<GroupPositionTraits>;

  class CGNode;

  struct Edges
  {
    uint32_t inputNodeCount = 0;
    uint32_t dependentNodeCount = 0;

    std::list<std::tuple<CGNode*, bool /* isWeak */>> inputNodes;
    std::list<std::tuple<CGNode*, bool /* isWeak */>> dependentNodes;
  };

  template <typename T>
  struct MemDeleter
  {
    void operator()(T* ptr) const { ::operator delete(ptr); }
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::cg