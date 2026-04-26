#include <Muse2/Common/NodeBase.hpp>
#include <Muse2/StdSig/AggTradeSignal.hpp>
#include <Muse2/StdSig/PriceBookUpdateSignal.hpp>
#include <binapi/websocket.hpp>
#include <binapi/types.hpp>
#include <boost/asio/io_context.hpp>
#include <thread>
#include <string>

namespace muse2::comp
{
    class PriceBookUpdator final : public NodeBase
    {

    public:
        PriceBookUpdator(Engine &engine, const tinyxml2::XMLElement &config);

    private:
        bool onSignal(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SharedSig<PriceBookUpdateSignal>& sigPtr);
        muse2::SigName m_input;
        muse2::TableSpec m_tableSpec;
        muse2::SymbolIndexedTable::ColumnHandle<double> m_decayWeightTable;
        std::vector<std::vector<muse2::Price>> m_topLevels;
        std::vector<std::vector<double>> m_topSizes;

    };
}