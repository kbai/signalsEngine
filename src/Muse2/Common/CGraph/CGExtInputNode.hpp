#pragma once

#include "CGNodeWithValue.hpp"

namespace muse2::cg
{
  //------------------------------------------------------------------------------------------------------------------//

  template <typename TSig>
  class CGExtInputNode : public CGNodeWithValue<TSig>
  {
    static_assert(::muse2::IsSignal_v<TSig>);
    static_assert(std::is_standard_layout_v<TSig>);
    static_assert(std::is_trivially_copyable_v<TSig>);

  public:
    CGExtInputNode(CGEngine& cgEngine, const SigSymIndex& outputSigSymIndex)
      : CGNodeWithValue<TSig>(cgEngine, outputSigSymIndex, false, true)
    {}

  private:
    void onInputsSetup() final {}

    void onValueInit() final {}

    void onUpdate() final
    {
      auto& extSigPtr = this->getExtInputValue();
      if (extSigPtr)
      {
        std::memcpy(&this->getValueForWriting().h, extSigPtr.get(), extSigPtr->sigSize);
        extSigPtr.reset();
        this->commit();
      }
    }
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::cg