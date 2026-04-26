#pragma once

#include <Muse2/Common/NodeBase.hpp>
#include <Muse2/Common/SigLVC.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  class ShmemLVCPackPublisher final : public NodeBase
  {
  public:
    ShmemLVCPackPublisher(Engine& engine, const tinyxml2::XMLElement& config);

    void postInitialize() final;

  private:
    bool m_packVenues;
    bool m_clearOnResume;
    SigLVC m_lvc;
    SigName m_outSigName;
    std::vector<SigName> m_inSigNames;
    uint32_t m_sigCount;
    SigDim m_outSigDim;
    SigSize m_outSigSize;
    std::unordered_map<Venue, uint32_t> m_venueIndexMap;

    void onSignalReg(const SigName& sigName, const SigType& sigType) final;
    void createLvc();
    template <typename TInSig>
    void subscribe(uint32_t sigIndex, const SigName& sigName);
    template <typename TInSig>
    // NOLINTNEXTLINE(readability-identifier-naming)
    void onSignal_Signals(uint32_t sigIndex, SymbolVenueIndex symbolVenueIndex, const TInSig& sig);
    // NOLINTNEXTLINE(readability-identifier-naming)
    void onBadSignal_Signals(uint32_t sigIndex, SymbolVenueIndex symbolVenueIndex, NanoTimestamp time);
    template <typename TInSig>
    // NOLINTNEXTLINE(readability-identifier-naming)
    void onSignal_SignalsVenues(uint32_t sigIndex, SymbolVenueIndex symbolVenueIndex, const TInSig& sig);
    // NOLINTNEXTLINE(readability-identifier-naming)
    void onBadSignal_SignalsVenues(uint32_t sigIndex, SymbolVenueIndex symbolVenueIndex, NanoTimestamp time);
  };

  //------------------------------------------------------------------------------------------------------------------//
} // namespace muse2::comp
