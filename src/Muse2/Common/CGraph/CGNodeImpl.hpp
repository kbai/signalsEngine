#pragma once

#include "CGExtInputNode.hpp"
#include "Input.hpp"

namespace muse2::cg
{
  //------------------------------------------------------------------------------------------------------------------//

  template <typename TSig>
  Input<TSig> CGNode::getInput(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, bool isWeak, bool isOptional)
  {
    static_assert(IsSignalOrHeader_v<TSig>);

    const CGNode* inputNodePtr;
    SigSymIndex sigSymIndex{sigName, symbolVenueIndex};

    if constexpr (IsSignal_v<TSig>)
    {
      std::function<std::unique_ptr<CGNode>(CGEngine&, const SigSymIndex&)> extNodeCreator(
          [](CGEngine& cgEngine, const SigSymIndex& sigSymIndex) {
            return std::make_unique<muse2::cg::CGExtInputNode<TSig>>(cgEngine, sigSymIndex);
          });

      inputNodePtr = m_cgEngine.getInputNode(*this, TSig::TYPE, sigSymIndex, isWeak, &extNodeCreator);
    }
    else
    {
      inputNodePtr = m_cgEngine.getInputNode(*this, {}, sigSymIndex, isWeak);
    }

    if (inputNodePtr != nullptr)
    {
      return Input<TSig>(*inputNodePtr);
    }
    else
    {
      if (isOptional == false)
      {
        THROW_CONFIG_EX("Node " << getDescr() << " requested input " << m_cgEngine.getDescr(sigSymIndex)
                                << "; however, no such node found and the signal is not in the list of input signals.");
      }

      return {};
    }
  }

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::cg 
// #pragma once

// #include "CGNodeWithValue.hpp" // NOLINT(llvm-include-order)
// #include "CGNodeImpl.hpp"

// #include <Muse2/Common/Engine.hpp>

// #include <Muse2/StdSig/FloatSignal.hpp>

// namespace muse2::cg
// {
//   //------------------------------------------------------------------------------------------------------------------//

//   template <typename TSig>
//   class CGPublishingNode : public CGNodeWithValue<TSig>
//   {
//     static_assert(IsSignal_v<TSig>);

//   protected:
//     CGPublishingNode(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex,
//         bool isSticky = false, bool isExtInputNode = false)
//       : CGNodeWithValue<TSig>(cgEngine, {outSigName, outSymbolVenueIndex}, isSticky, isExtInputNode)
//     {}

//     CGPublishingNode(CGEngine& cgEngine, const SigName& outSigName, const Symbol& outSymbol, const Venue& outVenue,
//         bool isSticky = false, bool isExtInputNode = false)
//       : CGNodeWithValue<TSig>(cgEngine,
//           {outSigName, this->getEngine().getSymbolTable().getSymbolVenueIndex(outSymbol, outVenue)}, isSticky,
//           isExtInputNode)
//     {}
//   };

//   template <>
//   class CGPublishingNode<comp::FloatSignal> : public CGNodeWithValue<comp::FloatSignal>
//   {
//   protected:
//     CGPublishingNode(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex,
//         bool isSticky = false, bool isExtInputNode = false)
//       : CGNodeWithValue<comp::FloatSignal>(cgEngine, {outSigName, outSymbolVenueIndex}, isSticky, isExtInputNode)
//     {
//       new (&getValueForWriting()) comp::FloatSignal({}, std::numeric_limits<double>::quiet_NaN());
//     }

//     CGPublishingNode(CGEngine& cgEngine, const SigName& outSigName, const Symbol& outSymbol, const Venue& outVenue,
//         bool isSticky = false, bool isExtInputNode = false)
//       : CGPublishingNode(cgEngine, outSigName, getEngine().getSymbolTable().getSymbolVenueIndex(outSymbol, outVenue),
//           isSticky, isExtInputNode)
//     {}

//     void publish(NanoTimestamp time, double value)
//     {
//       auto& sig = getValueForWriting();
//       sig.h.time = time;
//       sig.value = value;

//       commit();
//     }
//   };

//   //------------------------------------------------------------------------------------------------------------------//

//   template <typename TThrottler>
//   class ThrottledPublishingNode : public CGPublishing------------//

//   template <typename TThrottler>
//   class ThrottledPublishingNode : public CGPublishingNode<comp::FloatSignal>
//   {
//   protected:
//     ThrottledPublishingNode(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex,
//         TThrottler&& throttler = {}, bool isSticky = false, bool isExtInputNode = false)
//       : CGPublishingNode<comp::FloatSignal>(cgEngine, outSigName, outSymbolVenueIndex, isSticky, isExtInputNode),
//         m_throttler(std::move(throttler))
//     {}

//     void publish(NanoTimestamp time, double value)
//     {
//       if (m_throttler(time, value))
//       {
//         auto& sig = getValueForWriting();
//         sig.h.time = time;
//         sig.value = value;

//         commit();
//       }
//     }

//   private:
//     TThrottler m_throttler;
//   };

  //------------------------------------------------------------------------------------------------------------------//
// end namespace muse2::cg
// 
// // 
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