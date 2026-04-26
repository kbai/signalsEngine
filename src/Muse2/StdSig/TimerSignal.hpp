#pragma once
#include <Muse2/Common/Signal.hpp>
namespace muse2::comp
{
struct TimerSignal: public ScalarSignal<TimerSignal>
{
    static constexpr SigType TYPE="Timer";
    static const SigTypeID TYPE_ID;

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);
    static std::vector<std::string> getCsvHeaders(const SigDims& sigDims){return {"Period"};};

    explicit TimerSignal(NanoTimestamp time={} ) : h(TYPE_ID, time, sizeof(TimerSignal)),period(period) {}
    TimerSignal(NanoTimestamp time, Clock::Duration period) : h(TYPE_ID, time, sizeof(TimerSignal)), period(period) {}

    SigHeader h;
    Clock::Duration period;
};
static_assert(IsSignal_v<TimerSignal>);
static_assert(std::is_standard_layout_v<TimerSignal> && std::is_trivially_copyable_v<TimerSignal>);


}// end namespace muse2::comp



