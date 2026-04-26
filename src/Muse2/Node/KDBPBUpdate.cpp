#include "KDBPBUpdate.hpp"
#ifdef CD
#undef CD
#endif
#include <date/tz.h>
#include <iomanip>

namespace muse2
{
    template <typename T>
    KDBPBUpdate<T>::KDBPBUpdate(Engine &engine, const tinyxml2::XMLElement &config)
        : NodeBase(engine, config),
          m_isBulletTime(engine.isBulletTime()),
          m_symbolTable(engine.getSymbolTable())
    {
        XMLConfig::parseAttribute(config, "Host", m_host);
        XMLConfig::parseAttribute(config, "Port", m_port);
        XMLConfig::parseAttribute(config, "Username", m_username, std::string());
        XMLConfig::parseAttribute(config, "Password", m_password, std::string());
        XMLConfig::parseAttribute(config, "Table", m_table, std::string("PriceBookUpdate"));
        XMLConfig::parseAttribute(config, "Output", m_output, muse2::SigName("KDBUpdate"));

        XMLConfig::parseAttribute(config, "Date", m_date, m_engine.getRunDate());
        XMLConfig::parseAttribute(config, "From", m_fromTime);
        XMLConfig::parseAttribute(config, "To", m_toTime);

        XMLConfig::parseAttribute(config, "BatchInterval", m_batchInterval, std::chrono::seconds(60));
        m_pubHandlePB = registerSignal<T>(m_output);
        m_sigStream = m_engine.registerSigStream(m_name);
    }

    template <typename T>
    void KDBPBUpdate<T>::postInitialize()
    {
        if (!connect(10))
        {
            THROW_CONFIG_EX("Could not connect to KDB at " << m_host << ":" << m_port << '.');
        }
    }

    template <typename T>
    void KDBPBUpdate<T>::startTx()
    {
        m_running = true;
        m_thread = std::thread(&KDBPBUpdate::run, this);
    }

    template <typename T>
    void KDBPBUpdate<T>::stopTx()
    {
        if (m_thread.joinable())
            m_thread.join();
    }

    template <typename T>
    void KDBPBUpdate<T>::doBatch(const std::string &query)
    {
        K result = k(m_handle, const_cast<char *>(query.c_str()), nullptr);

        if (!result)
        {
            std::cout << "query failed" << std::endl;
            LOG4CXX_ERROR(m_logger, "Timeslice query failed.");
            return;
        }
        else if (result->t == -128)
        {
            std::cout << "query failed" << result->s << std::endl;

            LOG4CXX_ERROR(m_logger, "Query error:" << result->s);
            return;
        }

        auto columnHeaders = kK(result->k)[0];
        auto colCount = columnHeaders->n;

        if (!colCount)
        {
            LOG4CXX_ERROR(m_logger, "No columns returned");
            return;
        }

        auto values = kK(result->k)[1];
        auto table = kK(values);
        auto rowCount = table[0]->n;

        processBatch(table);

        r0(result);
    }

    template <typename T>
    void KDBPBUpdate<T>::processBatch(K *table)
    {
        auto rowCount = table[0]->n;
        auto &clock = m_engine.getClock();

        std::cout << "number of rows:" << rowCount << std::endl;

        for (J row = 0; row < rowCount; row++)
        {
            try
            {
                if constexpr (std::is_same_v<T, muse2::comp::PriceBookUpdateSignal>)
                {
                    Symbol sym(kS(table[1])[row]);

                    auto symbolIndex = m_symbolTable.getSymbolIndex(sym);

                    NanoTimestamp ts = Clock::Duration(kJ(table[2])[row]) + clock.startOfDay();

                    Price price(kF(table[3])[row]);

                    Size size(kF(table[4])[row]);

                    OrderCount orderCount(kI(table[5])[row]);

                    int side(kI(table[6])[row]);

                    BookSide bookSide = side == 0 ? BookSide::BID : BookSide::ASK;

                    muse2::SharedSig<muse2::comp::PriceBookUpdateSignal> pbu = m_alloc.makeShared<muse2::comp::PriceBookUpdateSignal>(ts, price, size, orderCount, bookSide);

                    m_pubHandlePB.publish(symbolIndex, pbu, m_sigStream);
                }
                else
                {
                    if constexpr (std::is_same_v<T, muse2::comp::AggTradeSignal>)
                    {
                        Symbol sym(kS(table[1])[row]);

                        auto symbolIndex = m_symbolTable.getSymbolIndex(sym);

                        NanoTimestamp ts = Clock::Duration(kJ(table[2])[row]) + clock.startOfDay();

                        Price price(kF(table[3])[row]);

                        double size(kF(table[4])[row]);

                        double takerBuyVolume(kJ(table[6])[row]);

                        TradeID tradeId(kJ(table[7])[row]);

                        TradeID buyerId(kJ(table[8])[row]);

                        TradeID sellerId(kJ(table[8])[row]);

                        uint64_t isFuture(kJ(table[9])[row]);

                        const auto engineTime = m_engine.getClock().now();
                        muse2::SharedSig<muse2::comp::AggTradeSignal> pbu = m_alloc.makeShared<muse2::comp::AggTradeSignal>(
                            engineTime,
                            AggTrade{ts, tradeId, price, size, takerBuyVolume, buyerId, sellerId, isFuture});

                        m_pubHandlePB.publish(symbolIndex, pbu, m_sigStream);
                    }
                    else
                    {
                        LOG4CXX_ERROR(m_logger, "T is not implemented");
                    }
                }
            }
            catch (const std::exception &e)
            {
                std::cerr << e.what() << '\n';
            }
        }
    }

    template <typename T>
    bool KDBPBUpdate<T>::connect(uint32_t attempts)
    {
        char cred[m_username.size() + m_password.size() + 2];
        sprintf(cred, "%s:%s", m_username.c_str(), m_password.c_str());
        uint32_t attempt = 0;

        while (attempt < attempts)
        {
            attempt++;
            std::cout << attempt << std::endl;
            I handle = khpun(const_cast<char *>(m_host.c_str()), m_port, cred, 3000);
            std::cout << "past connect" << handle << std::endl;
            if (handle > 0)
            {
                m_handle = handle;
                LOG4CXX_INFO(m_logger, "Connected.");
                std::cout << "COnnected" << std::endl;
                return true;
            }
            else if (handle == 0)
            {
                LOG4CXX_FATAL(m_logger, "Could not connect: authentication error.");
                return false;
            }
            else if (handle == -1)
            {
                LOG4CXX_ERROR(m_logger, "Could not connect: connection error.");
            }
            else if (handle == -2)
            {
                LOG4CXX_ERROR(m_logger, "Could not connect: timeout.");
            }

            std::this_thread::sleep_for(std::chrono::seconds(3));
        }
        LOG4CXX_ERROR(m_logger, "Maximum number of connection attempts have been exhausted.");
        return false;
    }

    template <typename T>
    void KDBPBUpdate<T>::preStopTx() { m_running = false; }

    template <typename T>
    void KDBPBUpdate<T>::run()
    {
        std::stringstream ss;

        ss << std::setfill('0') << std::right << std::setw(4) << int(m_date.year()) << "." << std::setw(2) << unsigned(m_date.month())
           << "." << std::setw(2) << unsigned(m_date.day());

        auto dateStr = ss.str();

        std::cout << "start running" << m_fromTime << "To " << m_toTime << std::endl;
        for (auto from = m_fromTime.to_duration(); m_running.load(std::memory_order_relaxed) && from < m_toTime.to_duration(); from += m_batchInterval)
        {
            std::stringstream ssq;
            auto to = std::min(from + m_batchInterval, m_toTime.to_duration());

            if constexpr (std::is_same_v < T, muse2::comp::PriceBookUpdateSignal>)
            {

                ssq << "`time xasc select date,symbol,time,price,size,orderCount,side from  "
                    << m_table << " where date = " << dateStr << ", time within (" << std::chrono::duration_cast<std::chrono::nanoseconds>(from).count() << ","
                    << std::chrono::duration_cast<std::chrono::nanoseconds>(to).count() << ")";
            }
            else
            {
                static_assert(std::is_same_v < T, muse2::comp::AggTradeSignal>);
                ssq<< "`time xasc select date,symbol,time,price,size,takerBuyVolume,tradeId,buyerId,sellerId from  "
                    << m_table << " where date = " << dateStr << ", time within (" << std::chrono::duration_cast<std::chrono::nanoseconds>(from).count() << ","
                    << std::chrono::duration_cast<std::chrono::nanoseconds>(to).count() << ")";
            }
            std::cout << ssq.str() << std::endl;

            doBatch(ssq.str());
        }

        LOG4CXX_INFO(m_logger, "Done.");
        // m_sigStream->close();
        //  m_sigStream.close();
    }

    REGISTER_NODE_TYPE("", "KDBPBUpdate", [](Engine &engine, const tinyxml2::XMLElement &config)
                       { return std::make_unique<KDBPBUpdate<muse2::comp::PriceBookUpdateSignal>>(engine, config); });
    REGISTER_NODE_TYPE("", "KDBTradeUpdate", [](Engine &engine, const tinyxml2::XMLElement &config)
                       { return std::make_unique<KDBPBUpdate<muse2::comp::AggTradeSignal>>(engine, config); });
}