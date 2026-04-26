#pragma once

#include <Muse2/Common/NodeBase.hpp>
#include <Muse2/Common/SigLVC.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  class ShmemLVCPublisher final : public NodeBase
  {
  public:
    ShmemLVCPublisher(Engine& engine, const tinyxml2::XMLElement& config);

    void postInitialize() final;

  private:
    bool m_venuelessOnly;
    bool m_clearOnResume;
    SigName m_inSigName;
    SigLVC m_lvc;

    bool onSignal(const SigName&, SymbolVenueIndex symbolIndex, const SigPtr& sigPtr);
    void onBadSignal(const SigName&, SymbolVenueIndex symbolIndex, NanoTimestamp);
  };

  //------------------------------------------------------------------------------------------------------------------//
