#include <Muse2/Common/NodeBase.hpp>
#include <Muse2/Common/Registry.hpp>
#include <iostream>
#include <Muse2/StdSig/TimerSignal.hpp>
namespace muse2::comp
{
    class Dummy final : public NodeBase
    {
    public:
        Dummy(Engine &engine, const tinyxml2::XMLElement &config) : NodeBase(engine, config)
        {

            subscribe<TimerSignal>("Timer", MEMBER_SIGNAL_CB(onTimer));
        }

    private:
        bool onTimer(const SigName &, SymbolVenueIndex symbolVenueIndex, const SharedSig<TimerSignal> &tsig)
        {
           // tsig->csvPrint();
       //     std::cout << m_symbolTable.getSymbolVenue(symbolVenueIndex) << ":" << tsig->h.time << std::endl;
       return true;
        }
    };
}