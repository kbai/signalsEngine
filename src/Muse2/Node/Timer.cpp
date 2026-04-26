#include "Timer.hpp"
#include <Muse2/Common/Registry.hpp>

namespace muse2::comp
{
        //   bool kkk = []{std::cout << "hahaha" ; return true;}();

    REGISTER_NODE_TYPE({},"Timer",[](Engine& engine, const tinyxml2::XMLElement& config) {
        return std::make_unique<Timer<void>>(engine, config);});

    REGISTER_NODE_TYPE({},"SymbolTimer",[](Engine& engine,const tinyxml2::XMLElement& config){
        return std::make_unique<Timer<SymbolTraits>>(engine, config);
    });

    REGISTER_NODE_TYPE({},"SymbolVenueTimer",[](Engine& engine, const tinyxml2::XMLElement& config){
        return std::make_unique<Timer<SymbolVenueTraits>>(engine, config);
    });
}