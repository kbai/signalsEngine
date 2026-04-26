#include "TextPublisher.hpp"

#include <Muse2/Common/MarketDataIO.hpp>
#include <Muse2/Common/Registry.hpp>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  TextPublisher::TextPublisher(Engine& engine, const tinyxml2::XMLElement& config)
    : NodeBase(engine, config), m_sigWriter(config, m_engine.getOutputTimeShift(), m_engine.getFormatMap())
  {
    subscribe(parseSigSymList(), MEMBER_SIGNAL_CB(onSignal), MEMBER_BAD_SIGNAL_CB(onBadSignal));
  }

  //------------------------------------------------------------------------------------------------------------------//

  bool TextPublisher::onSignal(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr)
  {
    std::scoped_lock lock(m_mutex);

    m_sigWriter.write(sigName, symbolVenueIndex.ok() ? m_symbolTable.getSymbol(symbolVenueIndex) : Symbol(),
        symbolVenueIndex.ok() ? m_symbolTable.getVenue(symbolVenueIndex) : Venue(), *sigPtr);

    return true;
  }

  //------------------------------------------------------------------------------------------------------------------//

  void TextPublisher::onBadSignal(const SigName& sigName, SymbolVenueIndex symbolVenueIndex, NanoTimestamp time)
  {
    auto& symbol = m_symbolTable.getSymbol(symbolVenueIndex);
    auto& venue = m_symbolTable.getVenue(symbolVenueIndex);

    std::scoped_lock(m_mutex);

    m_sigWriter.writeBad(sigName, symbol, venue, time);
  }

  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_NODE_TYPE({}, "TextPublisher", [](Engine& engine, const tinyxml2::XMLElement& config) {
    return std::make_unique<TextPublisher>(engine, config);
  });

  //------------------------------------------------------------------------------------------------------------------//
}; // namespace muse2::comp
