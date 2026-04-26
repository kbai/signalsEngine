#include <Muse2/Common/CGraph/CGEngine.hpp>
#include <Muse2/Common/CGraph/CGPublishingNode.hpp>
#include <Muse2/Engine/Controller.hpp>
#include <Muse2/Node/CGraph/BookImbalanceCalculator.hpp>
#include <Muse2/StdSig/BookImbalanceSignal.hpp>
#include <Muse2/StdSig/PriceBookCommitSignal.hpp>
#include <Muse2/StdSig/PriceBookUpdateSignal.hpp>

#include <cmath>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <limits>
#include <sstream>
#include <string>

namespace
{
  using muse2::BookSide;
  using muse2::Clock;
  using muse2::NanoTimestamp;
  using muse2::OrderCount;
  using muse2::Price;
  using muse2::Size;
  using muse2::SigName;
  using muse2::StartupMode;
  using muse2::SymbolVenueIndex;
  using muse2::XMLConfig;
  using muse2::cg::CGEngine;
  using muse2::comp::BookImbalanceSignal;
  using muse2::comp::PriceBookCommitSignal;
  using muse2::comp::PriceBookUpdateSignal;

  [[nodiscard]] bool isFinite(double x) { return std::isfinite(x); }

  void require(bool cond, const std::string& msg)
  {
    if (!cond)
      throw std::runtime_error(msg);
  }

  void requireApprox(double actual, double expected, double eps, const std::string& msg)
  {
    if (!(std::isfinite(actual) && std::isfinite(expected)))
      throw std::runtime_error(msg + " (non-finite)");

    if (std::abs(actual - expected) > eps)
    {
      std::ostringstream os;
      os << msg << " (actual=" << actual << ", expected=" << expected << ", eps=" << eps << ")";
      throw std::runtime_error(os.str());
    }
  }

  class PBUpdateToCommitNode final : public muse2::cg::CGPublishingNode<PriceBookCommitSignal>
  {
  public:
    PBUpdateToCommitNode(CGEngine& cgEngine, const SigName& outSigName, SymbolVenueIndex symbolVenueIndex,
        const SigName& inputPbUpdateSigName)
      : muse2::cg::CGPublishingNode<PriceBookCommitSignal>(cgEngine, outSigName, symbolVenueIndex),
        m_inputPbUpdateSigName(inputPbUpdateSigName)
    {}

    void onInputsSetup() final
    {
      m_pbUpdateInput = this->template getInput<PriceBookUpdateSignal>(m_inputPbUpdateSigName, this->getSymbolVenueIndex());
    }

    void onUpdate() final
    {
      if (!m_pbUpdateInput.isUpdated())
        return;

      const auto& pbu = m_pbUpdateInput.getValue();

      const auto exchTime = NanoTimestamp(Clock::Duration(pbu.update.exchTime));
      const auto side = pbu.update.bookSide;
      const auto price = Price(pbu.update.price);
      const auto size = Size(pbu.update.size);
      const auto orderCount = OrderCount(pbu.update.orderCount);

      auto& book = this->getEngine().getPriceBookForWriting(this->getSymbolVenueIndex());

      book.lock();
      if (size == 0)
      {
        (void)book.removePriceLevel(side, exchTime, price);
      }
      else
      {
        (void)book.setPriceLevel(side, exchTime, price, size, orderCount);
      }
      const auto seqNo = book.getSeqNo();
      const auto trackLevelsSeqNo = book.getTrackLevelsSeqNo();
      const auto topChangedLevel = book.getTopChangedLevel();
      book.unlock();

      auto& out = getValueForWriting();
      out.h.time = pbu.h.time;
      out.seqNo = seqNo;
      out.trackLevelsSeqNo = trackLevelsSeqNo;
      out.topChangedLevel = topChangedLevel;
      commit();
    }

  private:
    SigName m_inputPbUpdateSigName;
    muse2::cg::Input<PriceBookUpdateSignal> m_pbUpdateInput;
  };

  class CaptureBookImbalanceNode final : public muse2::cg::CGNode
  {
  public:
    CaptureBookImbalanceNode(CGEngine& cgEngine, const SigName& inputSigName, SymbolVenueIndex symbolVenueIndex)
      : muse2::cg::CGNode(cgEngine),
        m_inputSigName(inputSigName),
        m_symbolVenueIndex(symbolVenueIndex)
    {}

    void onInputsSetup() final
    {
      m_input = this->template getInput<BookImbalanceSignal>(m_inputSigName, m_symbolVenueIndex);
    }

    void onUpdate() final
    {
      if (!m_input.isUpdated())
        return;

      const auto& v = m_input.getValue();
      lastTime = v.h.time;
      bidWeightedSize = v.bidWeightedSize;
      askWeightedSize = v.askWeightedSize;
      imbalance = v.imbalance;
      bestBidPx = v.bestBidPx;
      bestAskPx = v.bestAskPx;
      haveValue = true;
    }

    bool haveValue{false};
    NanoTimestamp lastTime{};
    double bidWeightedSize{std::numeric_limits<double>::quiet_NaN()};
    double askWeightedSize{std::numeric_limits<double>::quiet_NaN()};
    double imbalance{std::numeric_limits<double>::quiet_NaN()};
    double bestBidPx{std::numeric_limits<double>::quiet_NaN()};
    double bestAskPx{std::numeric_limits<double>::quiet_NaN()};

  private:
    SigName m_inputSigName;
    SymbolVenueIndex m_symbolVenueIndex;
    muse2::cg::Input<BookImbalanceSignal> m_input;
  };

} // namespace

int main()
{
  try
  {
    constexpr auto XML = R"(
<Muse2 BulletTime='yes' RunDate='2021-01-15'>
  <PriceBook/>
  <Tables>
    <Table Name='Symbols' Index='Symbol'>
      <CSV Columns='symbol:string,period:double'>
        <Row>BTC,1</Row>
      </CSV>
    </Table>
  </Tables>

  <SymbolTable>
    <Symbols Capacity='1' Table='Symbols:symbol'/>
    <Venues Capacity='1'/>
  </SymbolTable>
</Muse2>
)";

    XMLConfig xmlConfig(XML);
    muse2::Controller controller("engine-bullet-pbupdate-test", StartupMode::FORCE_NEW, xmlConfig);
    muse2::Engine& engine = controller;

    require(engine.isBulletTime(), "Engine is not in bullet-time mode");

    CGEngine cgEngine(engine, std::string("pbupdate-test"), /*rmUnusedNodes*/ false, /*cache*/ true);

    const auto pbUpdateSigName = SigName("PBUpdate");
    const auto commitSigName = SigName("Book");
    const auto imbalanceSigName = SigName("BookImbalance");

    auto pbPub = engine.registerSignal<PriceBookUpdateSignal>(nullptr, pbUpdateSigName);
    auto& alloc = engine.getSigAllocator();

    (void)cgEngine.addExtInputSignal(pbUpdateSigName);

    // Build a tiny CG graph:
    // PBUpdate (external input) -> commit (apply to engine PriceBook) -> BookImbalanceCalculator -> capture
    cgEngine.addNode(std::make_unique<PBUpdateToCommitNode>(cgEngine, commitSigName, SymbolVenueIndex{0}, pbUpdateSigName));
    cgEngine.addNode(std::make_unique<muse2::cg::BookImbalanceCalculator>(
        cgEngine, imbalanceSigName, SymbolVenueIndex{0}, commitSigName, /*bookDecay*/ 10.0, /*maxLevels*/ 0));

    auto captureNode = std::make_unique<CaptureBookImbalanceNode>(cgEngine, imbalanceSigName, SymbolVenueIndex{0});
    auto* capturePtr = captureNode.get();
    cgEngine.addNode(std::move(captureNode));

    cgEngine.initializeGraph();
    controller.start();

    const auto t0 = engine.getClock().startOfDay();

    // 1) Publish a BID update (book incomplete -> imbalance should be NaN)
    {
      const auto t = t0 + Clock::Duration(1);
      auto sig = alloc.makeShared<PriceBookUpdateSignal>(t, t, Price(100.0), Size(10), OrderCount(1), BookSide::BID);
      pbPub.publish(SymbolVenueIndex{0}, sig);
    }

    // 2) Publish an ASK update (now both sides available)
    {
      const auto t = t0 + Clock::Duration(2);
      auto sig = alloc.makeShared<PriceBookUpdateSignal>(t, t, Price(101.0), Size(20), OrderCount(1), BookSide::ASK);
      pbPub.publish(SymbolVenueIndex{0}, sig);
    }

    require(capturePtr->haveValue, "Did not receive BookImbalance output");
    require(isFinite(capturePtr->bestBidPx) && isFinite(capturePtr->bestAskPx), "Best bid/ask are not finite");
    requireApprox(capturePtr->bestBidPx, 100.0, 1e-12, "BestBidPx mismatch");
    requireApprox(capturePtr->bestAskPx, 101.0, 1e-12, "BestAskPx mismatch");

    // With just top levels, weights are 1.0, so imbalance = (10-20)/(10+20) = -1/3.
    require(isFinite(capturePtr->imbalance), "Imbalance is not finite");
    requireApprox(capturePtr->imbalance, -1.0 / 3.0, 1e-12, "Imbalance mismatch");

    // 2b) Add a deeper ASK level to validate log-distance weighting.
    // Weight for asks uses: exp(bookDecay * log(topAsk/px)) = (topAsk/px)^bookDecay.
    {
      const auto t = t0 + Clock::Duration(3);
      auto sig = alloc.makeShared<PriceBookUpdateSignal>(t, t, Price(102.0), Size(20), OrderCount(1), BookSide::ASK);
      pbPub.publish(SymbolVenueIndex{0}, sig);
    }

    require(capturePtr->haveValue, "Did not receive BookImbalance output after deeper ask");
    requireApprox(capturePtr->bestBidPx, 100.0, 1e-12, "BestBidPx mismatch after deeper ask");
    requireApprox(capturePtr->bestAskPx, 101.0, 1e-12, "BestAskPx mismatch after deeper ask");

    {
      constexpr double bookDecay = 10.0;
      const double bidWeighted = 10.0;
      const double askWeighted = 20.0 + 20.0 * std::exp(bookDecay * std::log(101.0 / 102.0));
      const double expected = (bidWeighted - askWeighted) / (bidWeighted + askWeighted);
      requireApprox(capturePtr->imbalance, expected, 1e-12, "Imbalance mismatch after deeper ask");
    }

    // 3) Remove the ask levels (size=0) -> imbalance should become NaN.
    {
      const auto t = t0 + Clock::Duration(4);
      auto sig2 = alloc.makeShared<PriceBookUpdateSignal>(t, t, Price(102.0), Size(0), OrderCount(0), BookSide::ASK);
      pbPub.publish(SymbolVenueIndex{0}, sig2);

      auto sig = alloc.makeShared<PriceBookUpdateSignal>(t, t, Price(101.0), Size(0), OrderCount(0), BookSide::ASK);
      pbPub.publish(SymbolVenueIndex{0}, sig);
    }

    // capturePtr updated again; after removal, one side empty -> BookImbalanceCalculator publishes NaNs.
    require(!isFinite(capturePtr->imbalance), "Expected NaN imbalance after removing one side");
    require(!isFinite(capturePtr->bestBidPx) || !isFinite(capturePtr->bestAskPx),
        "Expected NaN best bid/ask after removing one side");

    controller.stop();

    std::cout << "OK\n";
    return 0;
  }
  catch (const std::exception& e)
  {
    std::cerr << "TEST FAILED: " << e.what() << "\n";
    return 1;
  }
  catch (...)
  {
    std::cerr << "TEST FAILED: unknown exception\n";
    return 1;
  }
}
