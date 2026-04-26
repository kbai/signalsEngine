#pragma once

#include <Muse2/Common/NodeBase.hpp>
#include <Muse2/Common/SigConflRingBuffer.hpp>
#include <Muse2/Common/SigRingBuffer.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  template <typename TRingBuffer>
  class ShmemPublisherBase : public NodeBase
  {
  public:
    ShmemPublisherBase(Engine& engine, const tinyxml2::XMLElement& config);

    void onSignalReg(const SigName& sigName, const SigType&) final;
    void postInitialize() final;

  protected:
    std::string m_shName;
    bool m_venuelessSlotsOnly;
    uint32_t m_rbCapacity;
    TRingBuffer m_rb;
    std::vector<SigSym> m_inputSpec;
    std::vector<SigName> m_inputSigNames;

    virtual void createRingBuffer(const std::vector<SigSpec>& sigSpecs) = 0;

    void subscribe(const SigName& sigName, const SymbolVenue& symbolVenue, uint32_t sigIndex);
    void onSignal(uint32_t sigIndex, SymbolVenueIndex symbolIndex, const SigPtr& sigPtr);
    void onBadSignal(uint32_t sigIndex, SymbolVenueIndex symbolIndex, NanoTimestamp time);
  };

  //------------------------------------------------------------------------------------------------------------------//

  class ShmemPublisher final : public ShmemPublisherBase<SigRingBuffer>
  {
  public:
    ShmemPublisher(Engine& engine, const tinyxml2::XMLElement& config);

  private:
    void createRingBuffer(const std::vector<SigSpec>& sigSpecs) final;
  };

  //------------------------------------------------------------------------------------------------------------------//

  class ShmemConflPublisher final : public ShmemPublisherBase<SigConflRingBuffer>
  {
  public:
    ShmemConflPublisher(Engine& engine, const tinyxml2::XMLElement& config);

  private:
    void createRingBuffer(const std::vector<SigSpec>& sigSpecs) final;
  };

  //------------------------------------------------------------------------------------------------------------------//
} // namespace muse2::comp
