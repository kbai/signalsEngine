#pragma once

#include <Muse2/Common/CGraph/Types.hpp>

#include <memory>
#include <vector>

namespace muse2::cg
{
  //class CGNode;

  class CGListener
  {
  public:
    CGListener() = default;
    virtual ~CGListener() = default;
    CGListener(const CGListener&) = delete;
    CGListener(CGListener&&) = delete;

    bool operator=(const CGListener&) = delete;
    bool operator=(CGListener&&) = delete;

    virtual void onInitialize(std::size_t groupCount, const std::vector<std::unique_ptr<CGNode>>& nodes) = 0;
    virtual void start() {}
    virtual void onChange(GroupPosition groupPosition, const std::vector<NodePosition>& nodePositions) = 0;
    virtual void preStop() {}
    virtual void stop() {}
  };

} // end namespace muse2::cg