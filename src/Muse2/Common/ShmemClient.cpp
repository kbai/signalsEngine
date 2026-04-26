#include "ShmemClient.hpp"

#include "DateTime.hpp"

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  ShmemClient::ShmemClient(const std::string_view& instance)
    : m_instance(instance), m_instanceInfo(SharedAttach(), instance), m_symbolTable(SharedAttach(), instance)
  {}

  //------------------------------------------------------------------------------------------------------------------//

  const PriceBookLVC& ShmemClient::getBookLvc()
  {
    std::scoped_lock lock(m_bookLvcMutex);

    if (m_bookLvc.isInitialized())
      return m_bookLvc;

    m_bookLvc = PriceBookLVC(SharedAttach(), m_instance);

    return m_bookLvc;
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool ShmemClient::checkInstanceAlive() const
  {
    constexpr std::chrono::milliseconds CHECK_INTERVAL = std::chrono::milliseconds(500);

    return Clock::nonBulletNow() - m_instanceInfo.getHeartbeatTime()
        < m_instanceInfo.getHeartbeatPeriod() + CHECK_INTERVAL;
  }

  //------------------------------------------------------------------------------------------------------------------//
} // namespace muse2
