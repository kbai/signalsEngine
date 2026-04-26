#pragma once

#include <Muse2/Common/NodeBase.hpp>

#include <Muse2/Common/SigWriter/SigTextWriter.hpp>

#include <Muse2/Util/SpinMutex.hpp>

namespace muse2::comp
{
    class TextPublisher final: public NodeBase
    {
        public:
        TextPublisher(Engine& engine, const tinyxml2::XMLElement& config);
        private:
        SigTextWriter m_sigWriter;
        util::SpinMutex m_mutex;

        bool onSignal(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr);
        void onBadSignal(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, NanoTimestamp time);
    };
}// end namespace muse2::comp