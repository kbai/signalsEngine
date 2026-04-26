#pragma once

#include <Muse2/Common/GroupNodeBase.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  class CSVPublisher final : public GroupNodeBase
  {
  public:
    CSVPublisher(Engine& engine, const tinyxml2::XMLElement& config);

    void postInitialize() final;
    void stopRx() final;

  private:
    Registry& m_registry;
    bool m_hasGroupInputs;
    GroupParams m_groupParams;
    const SymbolTable& m_symbolTable;
    bool m_printDate;
    Clock::Duration m_outputTimeShift;
    uint32_t m_subsecondDigits;
    uint32_t m_pennyDigits;
    std::ostream* m_streamPtr = nullptr;
    bool m_isFstream;
    util::SpinMutex m_mutex;

    bool areSameTypeDims(const std::vector<SigName>& sigNames);
    bool onSignal(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr);
    void onGroup(SymbolVenueIndex symbolVenueIndex, const std::vector<SigPtr>& sigs);
    void onBadSignal(const SigName& sigName, SymbolVenueIndex symbolIndex, NanoTimestamp);
  };

  //-----------------------------------------------------------------------------------------------------------------//
} // namespace muse2::comp
