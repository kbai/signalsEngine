#include "TraderControl.hpp"

#include <Muse2/Common/DateTime.hpp>

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cmath>
#include <iostream>
#include <limits>
#include <string_view>

namespace muse2::comp
{
  TraderControl::TraderControl(Engine& engine, const tinyxml2::XMLElement& config)
    : NodeBase(engine, config)
    , m_socket(m_ioctx)
  {
    SigName outputSigName;
    XMLConfig::parseAttribute(config, "OutputControlSig", outputSigName, SigName("Control"));
    XMLConfig::parseAttribute(config, "ControlUdpPort", m_port, uint16_t(9999));
    if (m_port == 0)
    {
      if (const char* p = std::getenv("MUSE2_TRADER_CTRL_PORT"))
      {
        try
        {
          const auto v = std::stoul(p);
          if (v > 0 && v <= 65535)
            m_port = static_cast<uint16_t>(v);
        }
        catch (...) {}
      }
    }
    if (m_port == 0)
      m_port = 9999;

    m_controlPub = registerSignal<ControlSignal>(outputSigName);

    boost::system::error_code ec;
    boost::asio::ip::udp::endpoint ep(boost::asio::ip::make_address("127.0.0.1", ec), m_port);
    if (ec)
      throw std::runtime_error("TraderControl invalid bind address");

    m_socket.open(boost::asio::ip::udp::v4());
    m_socket.bind(ep);

    startReceive();
    m_thread = std::thread([this]() {
      try
      {
        m_ioctx.run();
      }
      catch (const std::exception& e)
      {
        std::cerr << "TraderControl io_context error: " << e.what() << std::endl;
      }
    });

    // Publish initial state.
    publishState(m_enabled.load(), m_volMult.load(), m_volIntercept.load(), m_maxPosition.load(), m_positionVolSlope.load(), m_btcUsdtMacdCoeff.load());
  }

  TraderControl::~TraderControl()
  {
    boost::system::error_code ec;
    m_socket.close(ec);
    m_ioctx.stop();
    if (m_thread.joinable())
      m_thread.join();
  }

  void TraderControl::startReceive()
  {
    m_socket.async_receive_from(
        boost::asio::buffer(m_rx),
        m_remote,
        [this](const boost::system::error_code& ec, std::size_t n) {
          if (!ec)
          {
            std::string msg(m_rx.data(), m_rx.data() + n);
            handleMessage(msg, m_remote);
          }
          // Keep listening unless socket closed.
          if (m_socket.is_open())
            startReceive();
        });
  }

  void TraderControl::publishState(bool enabled, double volMult, double volIntercept, double maxPosition, double positionVolSlope, double btcUsdtMacdCoeff)
  {
    const auto now = Clock::nonBulletNow();
    const auto sig = m_alloc.makeShared<ControlSignal>(now, enabled, volMult, volIntercept, maxPosition, positionVolSlope, btcUsdtMacdCoeff);
    // Publish to symbolVenueIndex 0; subscribers are wildcarded by default.
    m_controlPub.publish(SymbolVenueIndex{0}, sig);
  }

  void TraderControl::handleMessage(const std::string& msg, const boost::asio::ip::udp::endpoint& remote)
  {
    std::string s = msg;
    s.erase(std::remove(s.begin(), s.end(), '\n'), s.end());
    s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });

    const bool isGet = (s == "get" || s == "?" || s == "state");
    bool setKnown = false;
    bool enabled = m_enabled.load(std::memory_order_relaxed);
    double volMult = m_volMult.load(std::memory_order_relaxed);
    double volIntercept = m_volIntercept.load(std::memory_order_relaxed);
    double maxPosition = m_maxPosition.load(std::memory_order_relaxed);
    double positionVolSlope = m_positionVolSlope.load(std::memory_order_relaxed);
    double btcUsdtMacdCoeff = m_btcUsdtMacdCoeff.load(std::memory_order_relaxed);

    if (s == "1" || s == "on" || s == "true" || s == "enable" || s == "enabled")
    {
      enabled = true;
      setKnown = true;
    }
    else if (s == "0" || s == "off" || s == "false" || s == "disable" || s == "disabled")
    {
      enabled = false;
      setKnown = true;
    }

    // volMult commands:
    //   - "volmult 1.5"
    //   - "volmult=1.5"
    //   - "vm 1.5"
    // When volMult <= 0, it is treated as "unset".
    auto parseVolMult = [&]() -> bool {
      auto startsWith = [&](const char* prefix) -> bool {
        const std::string_view sv{s};
        const std::string_view pv{prefix};
        return sv.size() >= pv.size() && sv.substr(0, pv.size()) == pv;
      };

      if (!(startsWith("volmult") || startsWith("vm")))
        return false;

      // Find the start of the number.
      const auto pos = s.find_first_of("0123456789.-");
      if (pos == std::string::npos)
        return false;

      const char* begin = s.c_str() + pos;
      char* end = nullptr;
      const double v = std::strtod(begin, &end);
      if (end == begin)
        return false;

      // Allow setting 0 to mean "unset"; ignore NaN/inf.
      if (!std::isfinite(v))
        return false;

      volMult = v;
      return true;
    }();

    if (parseVolMult)
      setKnown = true;

    // volIntercept commands:
    //   - "volintercept 0.001"
    //   - "volintercept=0.001"
    //   - "vintercept 0.001"
    // Any finite value is accepted.
    auto parseVolIntercept = [&]() -> bool {
      auto startsWith = [&](const char* prefix) -> bool {
        const std::string_view sv{s};
        const std::string_view pv{prefix};
        return sv.size() >= pv.size() && sv.substr(0, pv.size()) == pv;
      };

      if (!(startsWith("volintercept") || startsWith("vintercept") || startsWith("volint")))
        return false;

      const auto pos = s.find_first_of("0123456789.-");
      if (pos == std::string::npos)
        return false;

      const char* begin = s.c_str() + pos;
      char* end = nullptr;
      const double v = std::strtod(begin, &end);
      if (end == begin)
        return false;
      if (!std::isfinite(v))
        return false;

      volIntercept = v;
      return true;
    }();

    if (parseVolIntercept)
      setKnown = true;

    // maxPosition commands:
    //   - "maxposition 0.5"
    //   - "maxposition=0.5"
    //   - "maxpos 0.5"
    //   - "positionlimit 0.5"
    // When maxPosition <= 0, it is treated as "unset" by Trader.
    auto parseMaxPosition = [&]() -> bool {
      auto startsWith = [&](const char* prefix) -> bool {
        const std::string_view sv{s};
        const std::string_view pv{prefix};
        return sv.size() >= pv.size() && sv.substr(0, pv.size()) == pv;
      };

      if (!(startsWith("maxposition") || startsWith("maxpos") || startsWith("positionlimit") || startsWith("poslimit")))
        return false;

      const auto pos = s.find_first_of("0123456789.-");
      if (pos == std::string::npos)
        return false;

      const char* begin = s.c_str() + pos;
      char* end = nullptr;
      const double v = std::strtod(begin, &end);
      if (end == begin)
        return false;
      if (!std::isfinite(v))
        return false;

      maxPosition = v;
      return true;
    }();

    if (parseMaxPosition)
      setKnown = true;

    // positionSlope commands:
    //   - "positionslope 1.0"
    //   - "positionslope=1.0"
    //   - "pslope 1.0"
    // Any finite value is accepted.
    auto parsePositionSlope = [&]() -> bool {
      auto startsWith = [&](const char* prefix) -> bool {
        const std::string_view sv{s};
        const std::string_view pv{prefix};
        return sv.size() >= pv.size() && sv.substr(0, pv.size()) == pv;
      };

      if (!(startsWith("positionslope") || startsWith("pslope") || startsWith("positionslopes")))
        return false;

      const auto pos = s.find_first_of("0123456789.-");
      if (pos == std::string::npos)
        return false;

      const char* begin = s.c_str() + pos;
      char* end = nullptr;
      const double v = std::strtod(begin, &end);
      if (end == begin)
        return false;
      if (!std::isfinite(v))
        return false;

      positionVolSlope = v;
      return true;
    }();

    if (parsePositionSlope)
      setKnown = true;

    // BTCUSDT MACD coefficient commands:
    //   - "macdcoeff 0.5"
    //   - "macdcoeff=0.5"
    //   - "btcmacdcoeff 0.5"
    auto parseBtcMacdCoeff = [&]() -> bool {
      auto startsWith = [&](const char* prefix) -> bool {
        const std::string_view sv{s};
        const std::string_view pv{prefix};
        return sv.size() >= pv.size() && sv.substr(0, pv.size()) == pv;
      };

      if (!(startsWith("macdcoeff") || startsWith("btcmacdcoeff") || startsWith("mcoeff")))
        return false;

      const auto pos = s.find_first_of("0123456789.-");
      if (pos == std::string::npos)
        return false;

      const char* begin = s.c_str() + pos;
      char* end = nullptr;
      const double v = std::strtod(begin, &end);
      if (end == begin)
        return false;
      if (!std::isfinite(v))
        return false;

      btcUsdtMacdCoeff = v;
      return true;
    }();

    if (parseBtcMacdCoeff)
      setKnown = true;

    if (setKnown)
    {
      const bool prevEnabled = m_enabled.exchange(enabled, std::memory_order_relaxed);
      const double prevVolMult = m_volMult.exchange(volMult, std::memory_order_relaxed);
      const double prevVolIntercept = m_volIntercept.exchange(volIntercept, std::memory_order_relaxed);
      const double prevMaxPosition = m_maxPosition.exchange(maxPosition, std::memory_order_relaxed);
      const double prevPosSlope = m_positionVolSlope.exchange(positionVolSlope, std::memory_order_relaxed);
      const double prevBtcMacdCoeff = m_btcUsdtMacdCoeff.exchange(btcUsdtMacdCoeff, std::memory_order_relaxed);
      if (prevEnabled != enabled || prevVolMult != volMult || prevVolIntercept != volIntercept || prevMaxPosition != maxPosition || prevPosSlope != positionVolSlope || prevBtcMacdCoeff != btcUsdtMacdCoeff)
        publishState(enabled, volMult, volIntercept, maxPosition, positionVolSlope, btcUsdtMacdCoeff);
    }

    if (isGet || setKnown)
    {
      // Backward compatible: response starts with '1' or '0'.
      const bool curEnabled = m_enabled.load(std::memory_order_relaxed);
      const double curVolMult = m_volMult.load(std::memory_order_relaxed);
      const double curVolIntercept = m_volIntercept.load(std::memory_order_relaxed);
      const double curMaxPosition = m_maxPosition.load(std::memory_order_relaxed);
      const double curPosSlope = m_positionVolSlope.load(std::memory_order_relaxed);
      const double curBtcMacdCoeff = m_btcUsdtMacdCoeff.load(std::memory_order_relaxed);
      std::string reply = curEnabled ? "1" : "0";
      reply += " volmult=";
      reply += std::to_string(curVolMult);
      reply += " volintercept=";
      reply += std::to_string(curVolIntercept);
      reply += " maxposition=";
      reply += std::to_string(curMaxPosition);
      reply += " positionslope=";
      reply += std::to_string(curPosSlope);
      reply += " macdcoeff=";
      reply += std::to_string(curBtcMacdCoeff);
      boost::system::error_code ec;
      m_socket.send_to(boost::asio::buffer(reply), remote, 0, ec);
    }
  }

  REGISTER_NODE_TYPE({}, "TraderControl", [](Engine& engine, const tinyxml2::XMLElement& config) {
    return std::make_unique<TraderControl>(engine, config);
  });
} // namespace muse2::comp
