#pragma once

#include "CurveWorker.hpp"

#include "Muse2/Common/CGraph/AbsDiffThrottler.hpp"
#include "Muse2/Common/CGraph/CGPublishingNode.hpp"
#include "Muse2/Common/CGraph/NonThrottler.hpp"

#include "Muse2/Common/Registry.hpp"
#include "Muse2/Common/XMLConfig.hpp"

#include "Muse2/StdSig/FloatSignal.hpp"

namespace muse2_rates::cgnode::short_term_interest_rate_curve
{
  template <typename TThrottler = muse2::cg::NonThrottler>
  class CurveValue final : public muse2::cg::ThrottledPublishingNode<TThrottler>
  {
  public:
    CurveValue(muse2::cg::CGEngine& cgEngine, const muse2::SigName& sigName, muse2::SymbolVenueIndex symbolVenueIndex,
        std::shared_ptr<CurveWorker> curveWorkerPtr, TThrottler&& throttler = {})
      : muse2::cg::ThrottledPublishingNode<TThrottler>(cgEngine, sigName, symbolVenueIndex, std::move(throttler)),
        m_curveWorkerPtr{std::move(curveWorkerPtr)}
    {}

    void start() final { m_curveWorkerPtr->start(); }
    void preStop() final { m_curveWorkerPtr->preStop(); }
    void stop() final { m_curveWorkerPtr->stop(); }

    ~CurveValue() final = default;
    CurveValue(const CurveValue& /*o*/) = delete;
    CurveValue(CurveValue&& /*o*/) noexcept = delete;
    CurveValue& operator=(const CurveValue& /*o*/) = delete;
    CurveValue& operator=(CurveValue&& /*o*/) noexcept = delete;

    void onInputsSetup() final {}

    void onUpdate() final
    {
      auto value = m_curveWorkerPtr->getCurveValue(this->getSymbolVenueIndex());
      if (value != CurveWorker::INVALID_VALUE)
      {
        this->publish(m_curveWorkerPtr->getMaxTime(), value);
      }
      else
      {
        this->invalidate();
      }
    }

  private:
    std::shared_ptr<CurveWorker> m_curveWorkerPtr;
  };

  template <typename TThrottler = muse2::cg::NonThrottler>
  class CurveLiquidityMid final : public muse2::cg::ThrottledPublishingNode<TThrottler>
  {
  public:
    CurveLiquidityMid(muse2::cg::CGEngine& cgEngine, const muse2::SigName& sigName,
        muse2::SymbolVenueIndex symbolVenueIndex, std::shared_ptr<CurveWorker> curveWorkerPtr,
        TThrottler&& throttler = {})
      : muse2::cg::ThrottledPublishingNode<TThrottler>(cgEngine, sigName, symbolVenueIndex, std::move(throttler)),
        m_curveWorkerPtr{std::move(curveWorkerPtr)}
    {}

    void start() final { m_curveWorkerPtr->start(); }
    void preStop() final { m_curveWorkerPtr->preStop(); }
    void stop() final { m_curveWorkerPtr->stop(); }

    ~CurveLiquidityMid() final = default;
    CurveLiquidityMid(const CurveLiquidityMid& /*o*/) = delete;
    CurveLiquidityMid(CurveLiquidityMid&& /*o*/) noexcept = delete;
    CurveLiquidityMid& operator=(const CurveLiquidityMid& /*o*/) = delete;
    CurveLiquidityMid& operator=(CurveLiquidityMid&& /*o*/) noexcept = delete;

    void onInputsSetup() final {}

    void onUpdate() final
    {
      auto value = m_curveWorkerPtr->getCurveLiquidityMid(this->getSymbolVenueIndex());
      if (value != CurveWorker::INVALID_VALUE)
      {
        this->publish(m_curveWorkerPtr->getMaxTime(), value);
      }
      else
      {
        this->invalidate();
      }
    }

  private:
    std::shared_ptr<CurveWorker> m_curveWorkerPtr;
  };
} // namespace muse2_rates::cgnode::short_term_interest_rate_curve
