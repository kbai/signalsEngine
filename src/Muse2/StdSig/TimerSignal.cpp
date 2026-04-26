#include <Muse2/Common/Registry.hpp>

#include <Muse2/StdSig/TimerSignal.hpp>

namespace muse2::comp
{
    
    REGISTER_SIGNAL_TYPE(TimerSignal);

    void TimerSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
    {
        auto& s= reinterpret_cast<const TimerSignal&>(sig);
        os << "period=" << std::chrono::duration_cast<std::chrono::duration<double>>(s.period).count() <<"s";
    }

    void TimerSignal::csvPrint(std::ostream& os, const SigHeader& sig)
    {
        auto& s = reinterpret_cast<const TimerSignal&>(sig);
        os << std::chrono::duration_cast<std::chrono::duration<double>>(s.period).count();
    }


}