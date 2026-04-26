#include "Net.hpp"

#include "Exception.hpp"
#include "String.hpp"

#include <cerrno>
#include <cstring>

#include <arpa/inet.h>
#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  in_addr_t getNetworkInterfaceAddr(std::string_view ifaceName)
  {
    int fd = -1;

    try
    {
      struct ::ifreq ifr;

      const auto ifaceNameLen = ifaceName.size();

      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-union-access)
      if (ifaceNameLen >= sizeof(ifr.ifr_name))
        THROW_EX(std::runtime_error, "Invalid interface name '" << ifaceName << "'.");

      std::memcpy(ifr.ifr_name, ifaceName.data(), ifaceNameLen); // NOLINT(cppcoreguidelines-pro-type-union-access)
      ifr.ifr_name[ifaceNameLen] = '\0';                         // NOLINT(cppcoreguidelines-pro-type-union-access)

      fd = ::socket(AF_INET, SOCK_DGRAM, 0);
      if (fd < 0)
        THROW_EX(std::runtime_error,
            STACK_MSG("Could not get IP address of interface '" << ifaceName << "' [Could not create socket.]",
                ::strerror(errno)));

      if (::ioctl(fd, SIOCGIFADDR, &ifr) == -1)
      {
        THROW_EX(std::runtime_error,
            STACK_MSG("Could not get IP address of interface '" << ifaceName << "' [Could not call ioctl.]",
                ::strerror(errno)));
      }

      ::close(fd);

      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast, cppcoreguidelines-pro-type-union-access)
      return reinterpret_cast<const sockaddr_in*>(&ifr.ifr_addr)->sin_addr.s_addr;
    }
    catch (...)
    {
      if (fd >= 0)
        ::close(fd);

      throw;
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  MulticastEndpoint parseMulticastEndpoint(std::string_view str)
  {
    constexpr auto EXPECTED_FORMAT_MSG = "Expected format: '[iface:]mcastAddr:mcastPort'.";

    auto strParts = splitString(str, ":", false, true);

    std::string* mcastAddrStrPtr = nullptr;
    std::string* mcastPortStrPtr = nullptr;

    std::string ifaceName;
    in_addr_t ifaceAddr;

    switch (strParts.size())
    {
      case 2:
        // Format: addr:port
        ifaceAddr = INADDR_ANY; // INADDR_ANY is byte-order-neutral
        mcastAddrStrPtr = &strParts[0];
        mcastPortStrPtr = &strParts[1];
        break;

      case 3:
        // Format: iface:addr:port
        ifaceName = std::move(strParts[0]);
        ifaceAddr = getNetworkInterfaceAddr(ifaceName);
        mcastAddrStrPtr = &strParts[1];
        mcastPortStrPtr = &strParts[2];
        break;

      default:
        THROW_EX(
            std::runtime_error, "Invalid multicast endpoint specification '" << str << "'. " << EXPECTED_FORMAT_MSG);
    }

    // Parse mcastAddr
    in_addr mcastAddr;
    if (!::inet_aton(mcastAddrStrPtr->c_str(), &mcastAddr))
      THROW_EX(std::runtime_error, "Invalid multicast address '" << *mcastAddrStrPtr << "'. " << EXPECTED_FORMAT_MSG);

    // Parse mcastPort
    in_port_t mcastPort;
    try
    {
      auto intPort = std::stoi(*mcastPortStrPtr);
      if (intPort < int(std::numeric_limits<in_port_t>::min()) || intPort > int(std::numeric_limits<in_port_t>::max()))
        THROW_EX(std::runtime_error, "Port is out of range.");

      mcastPort = htons(static_cast<in_port_t>(intPort));
    }
    catch (...)
    {
      THROW_EX(std::runtime_error, "Invalid multicast port '" << *mcastPortStrPtr << "'. " << EXPECTED_FORMAT_MSG);
    }

    return {ifaceName, ifaceAddr, mcastAddr.s_addr, mcastPort};
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool operator==(const MulticastEndpoint& e1, const MulticastEndpoint& e2)
  {
    return e1.ifaceName == e2.ifaceName && e1.ifaceAddr == e2.ifaceAddr && e1.mcastAddr == e2.mcastAddr
        && e1.mcastPort == e2.mcastPort;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::ostream& operator<<(std::ostream& os, const MulticastEndpoint& mcastEndpoint)
  {
    if (mcastEndpoint.ifaceAddr != INADDR_ANY)
      os << mcastEndpoint.ifaceName << ':';

    os << ::inet_ntoa({mcastEndpoint.mcastAddr}) << ':' << ntohl(mcastEndpoint.mcastPort);

    return os;
  }

  //------------------------------------------------------------------------------------------------------------------//

  std::istream& operator>>(std::istream& is, MulticastEndpoint& mcastEndpoint)
  {
    constexpr std::size_t N = 256;
    char buf[N];

    is.getline(buf, N);

    mcastEndpoint = parseMulticastEndpoint(buf);

    return is;
  }
}

  //------------------------------------------------------------------------------------------------------------------//
