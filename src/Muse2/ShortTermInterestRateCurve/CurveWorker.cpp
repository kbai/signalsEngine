#include <iostream>

#include "CurveWorker.hpp"

namespace muse2_rates::cgnode::short_term_interest_rate_curve
{
  CurveWorker::CurveWorker(muse2::cg::CGEngine& cgEngine)
    : m_cgEngine(cgEngine), m_logger{log4cxx::Logger::getLogger("CurveWorker")}
  {
    CWLOG_INFO("CurveWorker::CurveWorker");
  }

  CurveWorker::~CurveWorker()
  {
    CWLOG_INFO("CurveWorker::~CurveWorker");
    preStop();
    stop();

    CWLOG_INFO(m_bbo0Histogram.report("BBOWriteTime_minus_BBOSignalTime_Latency"));
    CWLOG_INFO("\n##########################################################\n");
    CWLOG_INFO(m_bbo1Histogram.report("BBOReceive(NowBegin_minus_MaxBboTime)"));
    CWLOG_INFO(m_prepareHistogram.report("Prepare_Latency"));
    CWLOG_INFO(m_calculatorHistogram.report("CurveCalculator_Latency"));
    CWLOG_INFO(m_evaluateAllHistogram.report("EvaluateAll_Latency"));
    CWLOG_INFO(m_optimEnd2EndHistogram.report("End_To_End_Latency(NowEnd_minus_MaxBboTime)"));
    // CWLOG_INFO("\n##########################################################\n");
    // CWLOG_INFO(m_bbo1Histogram.report("BBOMax_minus_BBOMin_Latency"));
    // CWLOG_INFO(m_pessimEnd2EndHistogram.report("Pessimistic_End_To_End_Latency(NowEnd_minus_BboMinIterationTime)"));
  }

  std::string CurveWorker::getName() const { return "ShortTermInterestRateCurve"; }

  void CurveWorker::initialize(const tinyxml2::XMLElement& xmlConfig)
  {
    // Config Xml Attributes
    constexpr auto ATTR_CPU = "CPU";
    constexpr auto ATTR_BBO_SIG = "BBOSig";
    constexpr auto ATTR_TICK_SIZES_TABLE = "TickSizesTable";
    constexpr auto ATTR_CLOSE_PRICES_TABLE = "ClosePricesTable";
    constexpr auto ATTR_WEIGHTS_TABLE = "WeightsTable";
    constexpr auto ATTR_SIGNIFICANT_CHANGE_THRESHOLD = "SignificantChangeThreshold";
    constexpr auto ATTR_INCLUDE_PACKS_BUNDLES_INPUT = "IncludePacksBundlesInput";
    constexpr auto ATTR_NUM_REPORT_ITERATIONS = "NumReportIterations";
    constexpr auto ATTR_NUM_WARMUP_ITERATIONS = "NumWarmupIterations";
    constexpr auto ATTR_LOG_CURVE_VALUES = "LogCurveValues";

    Config config;
    if (!m_cgEngine.getEngine().isBulletTime())
    {
      muse2::XMLConfig::parseAttribute(xmlConfig, ATTR_CPU, config.cpu);
    }

    muse2::XMLConfig::parseAttribute(
        xmlConfig, ATTR_SIGNIFICANT_CHANGE_THRESHOLD, config.significantChangeThreshold, -1.0);

    muse2::XMLConfig::parseAttribute(xmlConfig, ATTR_BBO_SIG, config.bboSigName, muse2::SigName("BBO"));
    muse2::XMLConfig::parseAttribute(xmlConfig, ATTR_BBO_SIG, config.tstatusSigName, muse2::SigName("TStatus"));
    muse2::XMLConfig::parseAttribute(xmlConfig, ATTR_TICK_SIZES_TABLE, config.tickSizesTableSpec);
    muse2::XMLConfig::parseAttribute(xmlConfig, ATTR_CLOSE_PRICES_TABLE, config.closePricesTableSpec);
    muse2::XMLConfig::parseAttribute(xmlConfig, ATTR_WEIGHTS_TABLE, config.weightsTableSpec);
    muse2::XMLConfig::parseAttribute(
        xmlConfig, ATTR_INCLUDE_PACKS_BUNDLES_INPUT, config.includePacksBundlesInput, true);
    muse2::XMLConfig::parseAttribute(
        xmlConfig, ATTR_NUM_REPORT_ITERATIONS, config.numReportIterations, std::numeric_limits<uint64_t>::max());
    muse2::XMLConfig::parseAttribute(xmlConfig, ATTR_NUM_WARMUP_ITERATIONS, config.numWarmupIterations, 100UL);
    muse2::XMLConfig::parseAttribute(xmlConfig, ATTR_LOG_CURVE_VALUES, config.logCurveValues, false);

    initialize(config);
  }

  void CurveWorker::initialize(const Config& config)
  {
    // CPU core to pin this CurveWorker to
    m_cpu = config.cpu;
    CWLOG_INFO("m_cpu=" << m_cpu);

    m_numReportIterations = config.numReportIterations;
    CWLOG_INFO("m_numReportIterations=" << m_numReportIterations);

    m_numWarmupIterations = config.numWarmupIterations;
    CWLOG_INFO("m_numReportIterations=" << m_numReportIterations);

    // Log curve values i.e. log BBO, M, W and Y. These will be used to match with python
    m_logCurveValues = config.logCurveValues;
    CWLOG_INFO("m_logCurveValues=" << m_logCurveValues);

    m_includePacksBundlesInput = config.includePacksBundlesInput;
    CWLOG_INFO("m_includePacksBundlesInput=" << m_includePacksBundlesInput);

    m_significantChangeCheckDisabled = true;
    if (config.significantChangeThreshold > DBL_EPSILON)
    {
      m_significantChangeCheckDisabled = false;
    }
    CWLOG_INFO("m_significantChangeCheckDisabled=" << m_significantChangeCheckDisabled);

    auto& engine = m_cgEngine.getEngine();
    auto& symbolTable = engine.getSymbolTable();

    m_universeSize = symbolTable.getSymbolVenueCapacity();
    CWLOG_INFO("m_universeSize=" << m_universeSize);

    // Size properly M, W and Y based on the universeSize
    m_valuesM.resize(m_universeSize, 0.0);
    m_valuesW.resize(m_universeSize, 0.0);
    m_valuesYThreshold.resize(m_universeSize, 0.0);
    m_tickSizes.resize(m_universeSize, 0.0);
    m_valuesYPing.resize(m_universeSize, INVALID_VALUE);
    m_valuesYPong.resize(m_universeSize, INVALID_VALUE);
    m_pValuesY = &m_valuesYPing;

    // Local BBO Cache
    m_bboMutexsPtr = std::make_unique<std::vector<muse2::util::SpinMutex>>(m_universeSize);
    m_bbos.resize(m_universeSize);

    if (m_logCurveValues)
    {
      m_bidSizes.resize(m_universeSize);
      m_bidPrices.resize(m_universeSize);
      m_askSizes.resize(m_universeSize);
      m_askPrices.resize(m_universeSize);
    }

    // setup BBO and TStatus trigger driven
    engine.subscribe<muse2::comp::TStatusSignal>(nullptr, config.tstatusSigName,
        [this](const muse2::SigName& /*sigName*/, muse2::SymbolVenueIndex symbolIndex,
            const muse2::SharedSig<muse2::comp::TStatusSignal>& sigPtr) {
          this->onTStatusEvent(symbolIndex, sigPtr);
          return true;
        });
    CWLOG_INFO("TStatus: registered onTStatusEvent with engine.subscribe");

    // setup BBO trigger driven
    if (engine.isBulletTime())
    {
      engine.subscribe<muse2::comp::BBOSignal>(nullptr, config.bboSigName,
          [this](const muse2::SigName& /*sigName*/, muse2::SymbolVenueIndex symbolIndex,
              const muse2::SharedSig<muse2::comp::BBOSignal>& sigPtr) {
            this->onBulletTime(symbolIndex, sigPtr);
            return true;
          });
      CWLOG_INFO("BBO: BulletTime registered onBulletTime with engine.subscribe");
    }
    else
    {
      engine.subscribe<muse2::comp::BBOSignal>(nullptr, config.bboSigName,
          [this](const muse2::SigName& /*sigName*/, muse2::SymbolVenueIndex symbolIndex,
              const muse2::SharedSig<muse2::comp::BBOSignal>& sigPtr) {
            this->onBboEvent(symbolIndex, sigPtr);
            return true;
          });
      CWLOG_INFO("BBO: RealTime registered onBboEvent with engine.subscribe");
    }

    // SignificantChangeThreshold with previous to trigger CG Graph EvaluateAll
    CWLOG_INFO("significantChangeThreshold=" << config.significantChangeThreshold);
    // TickSizes table and normalize SignificantChangeThreshold by tick size
    CWLOG_INFO("tickSizesTableSpec.tableName=" << config.tickSizesTableSpec.tableName);
    auto tickSizeColumn = engine.getSymbolVenueIndexedTable(config.tickSizesTableSpec.tableName)
                              .getColumnHandle<double>(config.tickSizesTableSpec);
    for (decltype(m_universeSize) i = 0; i < m_universeSize; ++i)
    {
      m_tickSizes[i] = tickSizeColumn[i];
      m_valuesYThreshold[i] = config.significantChangeThreshold * tickSizeColumn[i];
    }
    logVector("tickSizes: ", m_tickSizes);
    if (m_significantChangeCheckDisabled)
    {
      logVector("valuesYThreshold: ", m_valuesYThreshold);
    }

    // ClosePrices table (primarily used for Adjustments to apply to LiquidMid)
    CWLOG_INFO("closePricesTableSpec.tableName=" << config.closePricesTableSpec.tableName);
    auto closePricesColumn = engine.getSymbolVenueIndexedTable(config.closePricesTableSpec.tableName)
                                 .getColumnHandle<double>(config.closePricesTableSpec);

    // (Symbol)Weight i.e. Outright contrbuting (Used for computing F, S, B etc)
    CWLOG_INFO("weightsTableSpec.tableName=" << config.weightsTableSpec.tableName);
    auto weightsColumn = engine.getSymbolVenueIndexedTable(config.weightsTableSpec.tableName)
                             .getColumnHandle<std::string>(config.weightsTableSpec);

    // Determine Weight delimiter (Note Kdb table use , where as in csv use |)
    auto isComma{false};
    auto isPipe{false};
    for (decltype(m_universeSize) i = 0; i < m_universeSize; ++i)
    {
      if (weightsColumn[i].find(",") != std::string::npos)
      {
        isComma = true;
      }
      if (weightsColumn[i].find("|") != std::string::npos)
      {
        isPipe = true;
      }
    }
    auto weightDelimiter = std::string{};
    if (isComma && !isPipe)
    {
      weightDelimiter = ",";
    }
    else if (!isComma && isPipe)
    {
      weightDelimiter = "|";
    }
    else
    {
      throw muse2::ConfigException("Unable to determine weightDelimiter");
    }

    CurveCalculator::Inputs curveInputs;
    curveInputs.valuesLiquidMidAdjs.resize(m_universeSize, 0.0);

    // Compute F, LiquidMidAdjs and sizes
    for (decltype(m_universeSize) i = 0; i < m_universeSize; ++i)
    {
      // e.g. "ED1=1,ED2=1,ED3=1,ED4=1" or "ED1=1|ED2=1|ED3=1|ED4=1"
      // parts1 split by , or |
      auto parts1 = muse2::util::splitString(weightsColumn[i], weightDelimiter, true, false);
      if (parts1.empty())
      {
        throw muse2::ConfigException("Empty Outright Weights");
      }

      // Determine Type based on the Weights
      switch (parts1.size())
      {
        case 1: m_outrightSize++; break;
        case 2: m_spreadSize++; break;
        case 3: m_butterflySize++; break;
        case 4: m_packSize++; break;
        default:
          if (parts1.size() % 4 == 0UL)
          {
            m_bundleSize++;
          }
      }

      // Setup F and compute sumWeightedClosePrice & sumWeights
      double sumWeightedClosePrice = 0.0;
      int64_t sumWeights = 0;
      for (const auto& part1 : parts1)
      {
        // ED2=-1 i.e. must have 2 tokens OutrightVirtualSymbol and OutrightWeight
        auto parts2 = muse2::util::splitString(part1, "=", true, false);
        if (parts2.size() != 2)
        {
          throw muse2::ConfigException("Outright Weights split not 2 tokens");
        }
        auto outrightVirtual = parts2[0];
        auto outrightWeight = std::stoi(parts2[1]);
        // Given outrightVirtual-Symbol lookup OutrightVirtual-Index
        muse2::SymbolVenue symbolVenue;
        symbolVenue.symbol = outrightVirtual;
        auto outrightSymbolVenueIndex = symbolTable.lookupSymbolVenueIndex(symbolVenue);

        // Setup F
        double normOutrightWeight = outrightWeight;
        if (parts1.size() >= 4 && parts1.size() % 4 == 0)
        {
          normOutrightWeight = normOutrightWeight / static_cast<double>(parts1.size());
        }

        curveInputs.rowIndexF.emplace_back(i);
        curveInputs.columnIndexF.emplace_back(outrightSymbolVenueIndex.get());
        curveInputs.valuesF.emplace_back(normOutrightWeight);

        if (m_includePacksBundlesInput)
        {
          // Compute sumWeightedClosePrice and sumWeights
          sumWeightedClosePrice += (closePricesColumn[outrightSymbolVenueIndex.get()] * outrightWeight);
          sumWeights += outrightWeight;
        }
      }

      // Compute Adjustment only applies to packs and bundles
      if (parts1.size() >= 4 && parts1.size() % 4 == 0 && sumWeights > 0)
      {
        curveInputs.valuesLiquidMidAdjs[i] = sumWeightedClosePrice / static_cast<double>(sumWeights);
      }
    }

    // Curve Sizes
    curveInputs.outrightSize = m_outrightSize;
    curveInputs.spreadSize = m_spreadSize;
    curveInputs.butterflySize = m_butterflySize;
    curveInputs.packSize = m_packSize;
    curveInputs.bundleSize = m_bundleSize;

    // Derive S and B from F
    auto currentRowIndexF = MKL_INT{0};
    for (auto j = size_t{0}; j < curveInputs.rowIndexF.size(); ++j)
    {
      // Skip Outrights
      if (curveInputs.rowIndexF[j] < static_cast<MKL_INT>(m_outrightSize))
      {
        currentRowIndexF = curveInputs.rowIndexF[j + 1];
        continue;
      }

      curveInputs.rowIndexS.emplace_back(curveInputs.rowIndexF[j] - m_outrightSize);
      curveInputs.columnIndexS.emplace_back(curveInputs.columnIndexF[j]);
      curveInputs.valuesS.emplace_back(curveInputs.valuesF[j]);

      curveInputs.rowIndexB.emplace_back(curveInputs.rowIndexF[j] - m_outrightSize);
      curveInputs.columnIndexB.emplace_back(curveInputs.columnIndexF[j]);
      curveInputs.valuesB.emplace_back(-curveInputs.valuesF[j]);

      if ((j + 1) < curveInputs.rowIndexF.size() && currentRowIndexF < curveInputs.rowIndexF[j + 1])
      {
        curveInputs.rowIndexB.emplace_back(currentRowIndexF - m_outrightSize);
        curveInputs.columnIndexB.emplace_back(currentRowIndexF);
        curveInputs.valuesB.emplace_back(1.0);
        currentRowIndexF = curveInputs.rowIndexF[j + 1];
      }
    }
    curveInputs.rowIndexB.emplace_back(currentRowIndexF - m_outrightSize);
    curveInputs.columnIndexB.emplace_back(currentRowIndexF);
    curveInputs.valuesB.emplace_back(1.0);

    // Symbol universe and order
    std::vector<std::string> symbolsOrder;
    symbolsOrder.resize(m_universeSize);
    for (decltype(m_universeSize) i = 0; i < m_universeSize; ++i)
    {
      auto symbolVenue = symbolTable.getSymbolVenue(muse2::SymbolVenueIndex{i});
      symbolsOrder[i] = &symbolVenue.symbol.str[0];
    }

    // Log trading universe order and its sizes
    auto constraintSize = m_universeSize - m_outrightSize;
    CWLOG_INFO("m_outrightSize=" << m_outrightSize);
    CWLOG_INFO("m_spreadSize=" << m_spreadSize);
    CWLOG_INFO("m_butterflySize=" << m_butterflySize);
    CWLOG_INFO("m_packSize=" << m_packSize);
    CWLOG_INFO("m_bundleSize=" << m_bundleSize);
    CWLOG_INFO("constraintSize=" << constraintSize);
    logVector("symbolsOrder: ", symbolsOrder);

    // Log F
    logVector("rowIndexF: ", curveInputs.rowIndexF);
    logVector("columnIndexF: ", curveInputs.columnIndexF);
    logVector("valuesF: ", curveInputs.valuesF);

    // Log S
    logVector("rowIndexS: ", curveInputs.rowIndexS);
    logVector("columnIndexS: ", curveInputs.columnIndexS);
    logVector("valuesS: ", curveInputs.valuesS);

    // Log B
    logVector("rowIndexB: ", curveInputs.rowIndexB);
    logVector("columnIndexB: ", curveInputs.columnIndexB);
    logVector("valuesB: ", curveInputs.valuesB);

    // Log valuesLiquidMidAdjs
    logVector("valuesLiquidMidAdjs: ", curveInputs.valuesLiquidMidAdjs);

    // Setup CurveCalculator
    m_curveCalculator.initialize(std::move(curveInputs));

    m_isInitialized = true;
  }

  void CurveWorker::start()
  {
    if (m_isStartIssued)
    {
      return;
    }
    m_isStartIssued = true;

    if (!m_isInitialized)
    {
      throw muse2::RuntimeException("Cannot start as not initialized");
    }

    m_running.store(true, std::memory_order_release);

    auto& engine = m_cgEngine.getEngine();
    if (!engine.isBulletTime())
    {
      CWLOG_INFO("CurveWorker::start starting thread");
      m_threadPtr = std::make_unique<std::thread>(&CurveWorker::run, this);
    }
    else
    {
      CWLOG_INFO("CurveWorker::start starting without thread");
    }
  }

  void CurveWorker::preStop() { m_running.store(false, std::memory_order_release); }

  void CurveWorker::stop()
  {
    if (m_threadPtr && m_threadPtr->joinable())
    {
      m_threadPtr->join();
    }
  }

} // namespace muse2_rates::cgnode::short_term_interest_rate_curve
