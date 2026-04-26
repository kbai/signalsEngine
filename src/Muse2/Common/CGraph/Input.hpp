
#pragma once
#include "CGNodeWithValue.hpp"

namespace muse2::cg
{
  //------------------------------------------------------------------------------------------------------------------//

  template <typename TSig>
  class Input
  {
    static_assert(IsSignalOrHeader_v<TSig>);

  public:
    Input() = default;
    explicit Input(const CGNode& node) : m_nodePtr(&node) {}
    Input(const Input&) noexcept = default;
    Input(Input&&) noexcept = default;
    ~Input() = default;

    Input& operator=(const Input& input) noexcept = default;
    Input& operator=(Input&& input) noexcept = default;

    bool hasValue() const { return m_nodePtr->hasValue(); }

    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    const TSig& getValue() const { return reinterpret_cast<const TSig&>(m_nodePtr->getValue()); }

    bool isUpdated() const { return m_nodePtr->isUpdated(); }

    EvalSeq getEvalSeq() const { return m_nodePtr->getLastEvalSeq(); }

    const SigName& getSigName() const { return m_nodePtr->getSigName(); }

    SymbolVenueIndex getSymbolVenueIndex() const { return m_nodePtr->getSymbolVenueIndex(); }

    operator bool() const { return m_nodePtr != nullptr; } // NOLINT(google-explicit-constructor)

  private:
    const CGNode* m_nodePtr = nullptr;
  };

  //------------------------------------------------------------------------------------------------------------------//

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::cg
// #pragma once

// namespace muse2::cg
// {
//   //------------------------------------------------------------------------------------------------------------------//

//   class NonThrottler
//   {
//   public:
//     NonThrottler() = default;
//     inline bool operator()(NanoTimestamp, double) const noexcept { return true; }
//   };

//   //------------------------------------------------------------------------------------------------------------------//
// } // end namespace muse2::cg
// #pragma once

// #include <Muse2/Util/ArithmeticTypeWrapper.hpp>

// #include <cstdint>
// #include <limits>
// #include <list>

// namespace muse2::cg
// {
//   //------------------------------------------------------------------------------------------------------------------//

//   using EvalSeq = uint64_t;
//   constexpr EvalSeq INVALID_EVAL_SEQ = std::numeric_limits<EvalSeq>::max();

//   struct NodePositionTraits
//   {
//     using ValueType = uint16_t;
//     static constexpr ValueType UNDEFINED_VALUE = std::numeric_limits<ValueType>::max();
//   };

//   using NodePosition = muse2::util::ArithmeticTypeWrapper<NodePositionTraits>;

//   struct GroupPositionTraits
//   {
//     using ValueType = uint16_t;
//     static constexpr ValueType UNDEFINED_VALUE = std::numeric_limits<ValueType>::max();
//   };

//   using GroupPosition = muse2::util::ArithmeticTypeWrapper<GroupPositionTraits>;

//   class CGNode;

//   struct Edges
//   {
//     uint32_t inputNodeCount = 0;
//     uint32_t dependentNodeCount = 0;

//     std::list<std::tuple<CGNode*, bool /* isWeak */>> inputNodes;
//     std::list<std::tuple<CGNode*, bool /* isWeak */>> dependentNodes;
//   };

//   template <typename T>
//   struct MemDeleter
//   {
//     void operator()(T* ptr) const { ::operator delete(ptr); }
//   };

//   //------------------------------------------------------------------------------------------------------------------//
// } // end namespace muse2::cg