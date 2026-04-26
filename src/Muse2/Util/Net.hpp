#pragma once

#include <iostream>
#include <string_view>

#include <netinet/in.h>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  struct MulticastEndpoint
  {
    std::string ifaceName;
    in_addr_t ifaceAddr = 0;
    in_addr_t mcastAddr = 0;
    in_port_t mcastPort = 0;
  };

  in_addr_t getNetworkInterfaceAddr(std::string_view ifaceName);
  MulticastEndpoint parseMulticastEndpoint(std::string_view str);

  bool operator==(const MulticastEndpoint& e1, const MulticastEndpoint& e2);
  std::ostream& operator<<(std::ostream&, const MulticastEndpoint& mcastEndpoint);
  std::istream& operator>>(std::istream&, MulticastEndpoint& mcastEndpoint);
}

  //------------------------------------------------------------------------------------------------------------------//
