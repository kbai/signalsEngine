#pragma once

#include "CurveCalculator.hpp"

#include "Muse2/StdSig/BBOSignal.hpp"
#include "Muse2/StdSig/TStatusSignal.hpp"

#include "Muse2/Common/CGraph/CGPublishingNode.hpp"
#include "Muse2/Common/Exception.hpp"
#include "Muse2/Common/SymbolTable.hpp"
#include "Muse2/Common/XMLConfig.hpp"

#include "Muse2/Util/Histogram.hpp"
#include "Muse2/Util/Opt.hpp"
#include "Muse2/Util/SpinMutex.hpp"
#include "Muse2/Util/String.hpp"

#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <iomanip>
#include <limits>
#include <memory>
#include <mutex>
#include <thread>
#include <tuple>

#include <sched.h>

#ifdef CURVE_USE_STD_COUT_LOG
#define CWLOG_FATAL(_STRM) std::cout << _STRM << std::endl // NOLINT
#define CWLOG_WARN(_STRM) std::cout << _STRM << std::endl  // NOLINT
#define CWLOG_ERROR(_STRM) std::cout << _STRM << std::endl // NOLINT
#define CWLOG_INFO(_STRM) std::cout << _STRM << std::endl  // NOLINT
#define CWLOG_DEBUG(_STRM) std::cout << _STRM << std::endl // NOLINT
#define CWLOG_TRACE(_STRM) std::cout << _STRM << std::endl // NOLINT
#else
#define CWLOG_FATAL(_STRM) LOG4CXX_FATAL(m_logger, _STRM) // NOLINT
#define CWLOG_WARN(_STRM) LOG4CXX_WARN(m_logger, _STRM)   // NOLINT
#define CWLOG_ERROR(_STRM) LOG4CXX_ERROR(m_logger, _STRM) // NOLINT
#define CWLOG_INFO(_STRM) LOG4CXX_INFO(m_logger, _STRM)   // NOLINT
#define CWLOG_DEBUG(_STRM) LOG4CXX_DEBUG(m_logger, _STRM) // NOLINT
#define CWLOG_TRACE(_STRM) LOG4CXX_TRACE(m_logger, _STRM) // NOLINT
#endif

namespace muse2_rates::cgnode::short_term_interest_rate_curve
{
  class CurveWorker
  {
  public:
    constexpr static double EPSILON{1e-8};
    constexpr static double DISABLED_W{0.0};
    constexpr static double DISABLED_M{1.0};
    constexpr static double INVALID_VALUE{std::numeric_limits<double>::max()};

    struct Config
    {
      int cpu{-1};
      double significantChangeThreshold{0.0};
      muse2::SigName bboSigName;
      muse2::SigName tstatusSigName;
      muse2::TableSpec tickSizesTableSpec;
      muse2::TableSpec closePricesTableSpec;
      muse2::TableSpec weightsTableSpec;
      bool includePacksBundlesInput{false};
      uint64_t numReportIterations{0};
      uint64_t numWarmupIterations{0};
      bool logCurveValues{false};
    };

    explicit CurveWorker(muse2::cg::CGEngine& cgEngine);
    ~CurveWorker();

    CurveWorker() = delete;
    CurveWorker(const CurveWorker& /*o*/) = delete;
    CurveWorker(CurveWorker&& /*o*/) noexcept = delete;
    CurveWorker& operator=(const CurveWorker& /*o*/) = delete;
    CurveWorker& operator=(CurveWorker&& /*o*/) noexcept = delete;

    [[nodiscard]] std::string getName() const;

    [[nodiscard]] double getCurveValue(muse2::SymbolVenueIndex index) const;
    [[nodiscard]] double getLastCurveValue(muse2::SymbolVenueIndex index) const;
    [[nodiscard]] double getCurveWeight(muse2::SymbolVenueIndex index) const;
    [[nodiscard]] double getCurveLiquidityMid(muse2::SymbolVenueIndex index) const;
    [[nodiscard]] muse2::NanoTimestamp getMaxTime() const;

    // Mimicking Node life cycle interface
    void initialize(const tinyxml2::XMLElement& xmlConfig);
    void initialize(const Config& config);
    void start();
    void preStop();
    void stop();

  private:
    struct BboData
    {
      double bidPrice{0.0};
      double askPrice{0.0};
      uint32_t bidSize{0};
      uint32_t askSize{0};
      muse2::NanoTimestamp signalTime{};
      muse2::NanoTimestamp writeTime{};
      bool isChanged{false};
      bool isOpen{false};
    };

    void invalidateBbo(BboData& bbo);
    void onTStatusEvent(
        muse2::SymbolVenueIndex symbolIndex, const muse2::SharedSig<muse2::comp::TStatusSignal>& sigPtr);
    void onBboEvent(muse2::SymbolVenueIndex symbolIndex, const muse2::SharedSig<muse2::comp::BBOSignal>& sigPtr);
    BboData getBbo(uint32_t index);

    bool prepareCurveCalculatorInput();
    bool significantChange();

    void runIter();
    void run();
    void onBulletTime(muse2::SymbolVenueIndex symbolIndex, const muse2::SharedSig<muse2::comp::BBOSignal>& sigPtr);

    template <typename TVector>
    void logVector(const std::string& context, const TVector& vec, int precision = 0, bool logIndex = true);

    uint32_t m_outrightSize{0};
    uint32_t m_spreadSize{0};
    uint32_t m_butterflySize{0};
    uint32_t m_packSize{0};
    uint32_t m_bundleSize{0};
    uint32_t m_universeSize{0};
    bool m_includePacksBundlesInput{false};

    std::atomic_bool m_running{false};

    std::unique_ptr<std::vector<muse2::util::SpinMutex>> m_bboMutexsPtr;
    std::vector<BboData> m_bbos;

    muse2::NanoTimestamp m_maxTime{};
    muse2::NanoTimestamp m_prevMaxTime{};
    muse2::NanoTimestamp m_minIterBboTime{};

    bool m_significantChangeCheckDisabled{true};
    std::vector<double> m_valuesYThreshold;
    std::vector<double> m_valuesYPing;
    std::vector<double> m_valuesYPong;
    std::vector<double>* m_pValuesY{nullptr};
    std::vector<double> m_tickSizes;
    std::vector<double> m_valuesW;
    std::vector<double> m_valuesM;

    CurveCalculator m_curveCalculator;
    muse2::cg::CGEngine& m_cgEngine;

    using Histogram = muse2::util::Histogram<0, 1000, 100>;
    Histogram m_bbo0Histogram;
    Histogram m_bbo1Histogram;
    Histogram m_prepareHistogram;
    Histogram m_calculatorHistogram;
    Histogram m_significantHistogram;
    Histogram m_evaluateAllHistogram;
    Histogram m_optimEnd2EndHistogram;
    // Histogram m_bbo2Histogram;
    // Histogram m_pessimEnd2EndHistogram;

    // For logging purpose only!
    bool m_logCurveValues{false};
    std::vector<double> m_bidSizes;
    std::vector<double> m_bidPrices;
    std::vector<double> m_askSizes;
    std::vector<double> m_askPrices;
    uint64_t m_curveIterations{0};
    uint64_t m_numReportIterations{0};
    uint64_t m_numWarmupIterations{0};

    log4cxx::LoggerPtr m_logger;

    int m_cpu{-1};
    std::unique_ptr<std::thread> m_threadPtr;
    bool m_isStartIssued{false};
    bool m_isInitialized{false};
  };

} // namespace muse2_rates::cgnode::short_term_interest_rate_curve

#include "CurveWorker_ipp.hpp"
