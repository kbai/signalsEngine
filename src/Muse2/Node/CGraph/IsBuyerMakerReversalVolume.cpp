#include "IsBuyerMakerReversalVolume.hpp"

#include <Muse2/Common/XMLConfig.hpp>

#include <cmath>
#include <string>

namespace muse2::cg
{
  IsBuyerMakerReversalVolume::IsBuyerMakerReversalVolume(
      CGEngine& cgEngine,
      const SigName& outSigName,
      SymbolVenueIndex outSymbolVenueIndex,
      const SigName& tradeSigName,
      PublishMode publishMode)
    : CGPublishingNode<muse2::comp::FloatSignal>(cgEngine, outSigName, outSymbolVenueIndex),
      m_tradeSigName(tradeSigName),
      m_publishMode(publishMode)
  {}

  void IsBuyerMakerReversalVolume::onInputsSetup()
  {
    m_tradeInput = this->template getInput<muse2::comp::AggTradeSignal>(m_tradeSigName, this->getSymbolVenueIndex());
  }

  void IsBuyerMakerReversalVolume::onUpdate()
  {
    if (!m_tradeInput.isUpdated())
    {
      return;
    }

    const auto& tradeSignal = m_tradeInput.getValue();

    const double tradeSize = tradeSignal.aggTrade.size;
    const bool isBuyerMaker = (tradeSignal.aggTrade.takerBuyVolume != 0);

    if (!m_hasPrev)
    {
      m_hasPrev = true;
      m_prevIsBuyerMaker = isBuyerMaker;
      m_runVolume = tradeSize;
      return;
    }

    if (isBuyerMaker == m_prevIsBuyerMaker)
    {
      m_runVolume += tradeSize;
      return;
    }

    // The sign flipped on this trade: publish how much volume accumulated
    // under the previous sign before the reversal.

    // Binance `isBuyerMaker` means the buyer was the maker (so the taker was selling).
    // We therefore treat `prevIsBuyerMaker==true` as "sell" volume and `false` as "buy" volume.
    const bool prevWasSell = m_prevIsBuyerMaker;
    const bool shouldPublish = (m_publishMode == PublishMode::All)
        || (m_publishMode == PublishMode::SellOnly && prevWasSell)
        || (m_publishMode == PublishMode::BuyOnly && !prevWasSell);
    if (shouldPublish)
    {
      publish(tradeSignal.h.time, m_runVolume);
    }

    m_prevIsBuyerMaker = isBuyerMaker;
    m_runVolume = tradeSize;
  }

} // namespace muse2::cg

namespace
{
  muse2::CGNodeVector createFromConfig(muse2::cg::CGEngine& cgEngine, const tinyxml2::XMLElement& config)
  {
    constexpr auto ATTR_OUTPUT_SIGNAL = "OutputSignal";
    constexpr auto ATTR_OUTPUT_BUY_SIGNAL = "OutputBuySignal";
    constexpr auto ATTR_OUTPUT_SELL_SIGNAL = "OutputSellSignal";
    constexpr auto ATTR_TRADE_SIGNAL = "TradeSignal";

    std::string outputSignalName = "IsBuyerMakerReversalVolume";
    muse2::XMLConfig::parseAttribute(config, ATTR_OUTPUT_SIGNAL, outputSignalName, std::string("IsBuyerMakerReversalVolume"));

    std::string outputBuySignalName = outputSignalName + "Buy";
    muse2::XMLConfig::parseAttribute(config, ATTR_OUTPUT_BUY_SIGNAL, outputBuySignalName, outputBuySignalName);

    std::string outputSellSignalName = outputSignalName + "Sell";
    muse2::XMLConfig::parseAttribute(config, ATTR_OUTPUT_SELL_SIGNAL, outputSellSignalName, outputSellSignalName);

    std::string tradeSignalName = "Trade";
    muse2::XMLConfig::parseAttribute(config, ATTR_TRADE_SIGNAL, tradeSignalName, std::string("Trade"));

    const auto outSigName = muse2::SigName(outputSignalName);
    const auto outBuySigName = muse2::SigName(outputBuySignalName);
    const auto outSellSigName = muse2::SigName(outputSellSignalName);
    const auto inTradeSigName = muse2::SigName(tradeSignalName);

    auto symbolVenueCapacity = cgEngine.getEngine().getSymbolTable().getSymbolVenueCapacity();

    muse2::CGNodeVector nodeVector;
    nodeVector.reserve(symbolVenueCapacity * 3);

    for (muse2::SymbolVenueIndex symbolVenueIndex = 0; symbolVenueIndex < symbolVenueCapacity; ++symbolVenueIndex)
    {
      nodeVector.emplace_back(std::make_unique<muse2::cg::IsBuyerMakerReversalVolume>(
        cgEngine, outSigName, symbolVenueIndex, inTradeSigName, muse2::cg::IsBuyerMakerReversalVolume::PublishMode::All));

      nodeVector.emplace_back(std::make_unique<muse2::cg::IsBuyerMakerReversalVolume>(
        cgEngine, outBuySigName, symbolVenueIndex, inTradeSigName, muse2::cg::IsBuyerMakerReversalVolume::PublishMode::BuyOnly));

      nodeVector.emplace_back(std::make_unique<muse2::cg::IsBuyerMakerReversalVolume>(
        cgEngine, outSellSigName, symbolVenueIndex, inTradeSigName, muse2::cg::IsBuyerMakerReversalVolume::PublishMode::SellOnly));
    }

    return nodeVector;
  }

  // NOLINTNEXTLINE(cert-err58-cpp)
  REGISTER_CGNODE_BUILDER("CG", "IsBuyerMakerReversalVolume", createFromConfig)

} // namespace
