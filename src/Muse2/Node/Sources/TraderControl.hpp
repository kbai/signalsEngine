#pragma once

#include <Muse2/Common/NodeBase.hpp>
#include <Muse2/StdSig/ControlSignal.hpp>

#include <boost/asio/io_context.hpp>
#include <boost/asio/ip/udp.hpp>

#include <atomic>
#include <thread>
#include <array>

namespace muse2::comp
{
  class TraderControl final : public NodeBase
  {
  public:
    TraderControl(Engine& engine, const tinyxml2::XMLElement& config);
    ~TraderControl() override;

  private:
    void startReceive();
    void handleMessage(const std::string& msg, const boost::asio::ip::udp::endpoint& remote);
    void publishState(bool enabled, double volMult, double volIntercept, double maxPosition, double positionVolSlope, double btcUsdtMacdCoeff);

    boost::asio::io_context m_ioctx;
    boost::asio::ip::udp::socket m_socket;
    boost::asio::ip::udp::endpoint m_remote;
    std::array<char, 512> m_rx{};
    std::thread m_thread;

    PubHandle<ControlSignal> m_controlPub;
    std::atomic<bool> m_enabled{true};
    std::atomic<double> m_volMult{0.0};
    std::atomic<double> m_volIntercept{0.0};
    std::atomic<double> m_maxPosition{0.0};
    std::atomic<double> m_positionVolSlope{0.0};
    std::atomic<double> m_btcUsdtMacdCoeff{0.0};
    uint16_t m_port{9999};
  };
} // namespace muse2::comp
