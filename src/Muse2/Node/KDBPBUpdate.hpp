#pragma once
#include <Muse2/Common/NodeBase.hpp>
#include <Muse2/Common/MarketData.hpp>
#include <Muse2/StdSig/PriceBookUpdateSignal.hpp>
#include <Muse2/StdSig/AggTradeSignal.hpp>

#define KXVER 3

#include <k.h>
#include <thread>

namespace muse2
{
    template <typename T>
    class KDBPBUpdate final : public muse2::NodeBase
    {
    public:
        KDBPBUpdate(muse2::Engine &engine, const tinyxml2::XMLElement &config);

        void postInitialize() final;
        void startTx() final;
        void preStopTx() final;
        void stopTx() final;

        void run();
        void doBatch(const std::string &query);
        void processBatch(K *table);
        bool connect(uint32_t attempts = 1);

        std::atomic_bool m_running{false};
        std::string m_host;
        uint16_t m_port;
        uint32_t m_maxRetry;
        std::string m_username;
        std::string m_password;
        std::string m_table;
        muse2::Date m_date;
        muse2::SigName m_output;
        muse2::TimeOfDay m_fromTime;
        muse2::TimeOfDay m_toTime;
        std::chrono::seconds m_batchInterval;
        muse2::Clock::Duration m_utcNyTimeShift;
        std::thread m_thread;
        I m_handle;

        bool m_isBulletTime;
        muse2::SigStreamHandle m_sigStream;
        muse2::SymbolTable &m_symbolTable;
        muse2::PubHandle<T> m_pubHandlePB;
    };
}