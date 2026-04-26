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