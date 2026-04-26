#include "Dummy.hpp"
namespace muse2::comp{

    REGISTER_NODE_TYPE({},"Dummy",[](Engine& engine, const tinyxml2::XMLElement& config) {
        return std::make_unique<Dummy>(engine, config);});
}