#pragma once

#include <Muse2/Common/KdbTraits.hpp>
#include <Muse2/Common/NodeBase.hpp>
#include <Muse2/Common/XMLConfig.hpp>

#include <Muse2/Util/SpinMutex.hpp>

#include <atomic>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  class KdbPublisher : public muse2::NodeBase
  {
  public:
    KdbPublisher(muse2::Engine& engine, const tinyxml2::XMLElement& config);

    void postInitialize() final;
    void preStopRx() final;
    void stopRx() final;
    void onSignalReg(const muse2::SigName& sigName, const muse2::SigType& sigType, const SigDims& sigDims) final;

  private:
    using KHandle = void*;

    void writeDataBuf(std::unique_lock<muse2::util::SpinMutex>& lock, bool async);
    bool onSignal(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr);
    bool connect(uint32_t attempts = 1);
    void asyncConnect();
    void logListSupportedSignals() const;
    void addCommonSchemaFields(kdbtraits::SchemaBuilderManager& schemaBuilder) const;

    bool m_publishHead = false;
    muse2::SymbolTable& m_symbolTable;
    muse2::Clock::Duration m_outputTimeShift;
    uint32_t m_batchSize;
    std::string m_host;
    uint16_t m_port;
    std::string m_username;
    std::string m_password;
    KHandle m_tableName;
    std::string m_qFunc;
    uint32_t m_reconnectAttempts;
    uint32_t m_reconnectTimeout;
    bool m_useTimespan;
    kdbtraits::SchemaBuilder::RequestedSchema m_schema;

    const muse2::KdbTraits* m_kdbTraits = nullptr;
    kdbtraits::SchemaBuilder::LayoutList m_kdbLayout;
    kdbtraits::KdbBufferManager m_kdbBuffer;
    SigTypeID m_registeredType = 0;
    std::atomic<int> m_handle = 0;
    std::thread m_connThread;
    std::atomic<bool> m_running = false;
    muse2::util::Sleep m_reconnectSleep;
    muse2::util::SpinMutex m_kdbUpdateMutex;
    muse2::util::SpinMutex m_kdbReconnectMutex;
    std::vector<muse2::SigSym> m_inputSigSyms;
  };

  //----------------------------------------------------------------------------------------------------------------//
} // namespace muse2::comp
