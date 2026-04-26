#include "Investing.hpp"
#include <boost/utility/string_view.hpp>
namespace muse2::comp
{

    Investing::Investing(Engine &engine, const tinyxml2::XMLElement &config) : NodeBase(engine, config), m_wsp(m_ioctx, "stream205.forexpros.com", "443")
    {

        SigName outputSigName;

        XMLConfig::parseAttribute(config, "OutputSig", outputSigName, SigName("Investing"));

        m_tradePub = registerSignal<TradeSignal>(outputSigName);
    }

    bool Investing::onMessage(const char *fl, int ec, std::string errmsg, const char *ptr, std::size_t size)
    {
        SymbolVenueIndex sbi;
        const auto now = Clock::nonBulletNow();
        Trade td;
        td.size = 0;
        td.price = 14;
        td.exchTime = now;

        //  std::cout << ptr << std::endl;
        boost::string_view sv(ptr);
        std::size_t a = sv.find("last_numeric");
        if (a != std::string::npos)
        {
            std::size_t beg = sv.find_first_of(":", a);
            std::size_t edn = sv.find_first_of(",", a);
            double value = boost::lexical_cast<double>(sv.substr(beg + 1, edn - beg - 1));
            //   std::cout << value << std::endl;
            td.price = value;
        }
        else
        {
            return true;
        }
        std::size_t b = sv.find("pid-");
        if (b != std::string::npos)
        {
            std::size_t beg = sv.find_first_of("-", b);
            std::size_t edn = sv.find_first_of(":", b);
            uint32_t id = boost::lexical_cast<int>(sv.substr(beg + 1, edn - beg - 1));
            if (m_channelMap.find(id) != m_channelMap.end())
            {
                sbi = m_symbolTable.getSymbolIndex(m_channelMap[id]);
            }
            else
            {
                std::cout << id << ",not found" << std::endl;
                return true;
            }
            //   std::cout << id << std::endl;
        }
        else
        {
            return true;
        }
        const auto &tradeSig = m_alloc.makeShared<TradeSignal>(now, td);
        m_tradePub.publish(sbi, tradeSig);

        return true;
    }

    void Investing::startTx()
    {
        std::vector<uint32_t> keys;
        std::transform(m_channelMap.cbegin(), m_channelMap.cend(),back_inserter(keys),[](const std::pair<uint32_t, muse2::Symbol>&  a){return a.first;});
        m_wsp.simple_hand_shake(TARGET, [&](const char *fl, int ec, std::string errmsg, const char *ptr, std::size_t size) -> bool
                                { return this->onMessage(fl, ec, errmsg, ptr, size); }, keys);
        //  m_wsp.simple_hand_shake(TARGET);
        m_hbThread = std::thread([&]()
                                 { m_ioctx.run(); });
    }

    void Investing::stopTx()
    {
        m_wsp.unsubscribe_all();
        if (m_hbThread.joinable())
        {
            m_hbThread.join();
        }
    }
    REGISTER_NODE_TYPE({}, "Investing", [](Engine &engine, const tinyxml2::XMLElement &config)
                       { return std::make_unique<Investing>(engine, config); });
}