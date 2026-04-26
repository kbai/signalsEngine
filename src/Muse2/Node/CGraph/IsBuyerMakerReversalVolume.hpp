#pragma once

#include <Muse2/Common/CGraph/CGPublishingNode.hpp>
#include <Muse2/StdSig/AggTradeSignal.hpp>
#include <Muse2/StdSig/FloatSignal.hpp>

namespace muse2::cg
{
  // Subscribes to `AggTradeSignal` (default signal name: "Trade").
  // Interprets `aggTrade.takerBuyVolume` as a boolean `isBuyerMaker` flag
  // (set by ExchangeData from Binance `m`).
  // Publishes the accumulated trade volume that occurred under the previous
  // sign whenever the flag flips.
  class IsBuyerMakerReversalVolume final : public muse2::cg::CGPublishingNode<muse2::comp::FloatSignal>
  {
  public:
    enum class PublishMode
    {
      All,
      BuyOnly,
      SellOnly,
    };

    IsBuyerMakerReversalVolume(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex outSymbolVenueIndex,
        const SigName& tradeSigName = SigName("Trade"), PublishMode publishMode = PublishMode::All);

    ~IsBuyerMakerReversalVolume() final = default;
    IsBuyerMakerReversalVolume(const IsBuyerMakerReversalVolume& /*o*/) = delete;
    IsBuyerMakerReversalVolume(IsBuyerMakerReversalVolume&& /*o*/) noexcept = delete;
    IsBuyerMakerReversalVolume& operator=(const IsBuyerMakerReversalVolume& /*o*/) = delete;
    IsBuyerMakerReversalVolume& operator=(IsBuyerMakerReversalVolume&& /*o*/) noexcept = delete;

    void onInputsSetup() final;
    void onUpdate() final;

  private:
    SigName m_tradeSigName;
    muse2::cg::Input<muse2::comp::AggTradeSignal> m_tradeInput;

    PublishMode m_publishMode = PublishMode::All;

    bool m_hasPrev = false;
    bool m_prevIsBuyerMaker = false;
    double m_runVolume = 0.0;
  };

} // namespace muse2::cg
