#include "BookImbalanceCalculator.hpp"

#include <Muse2/Common/XMLConfig.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>

namespace muse2::cg
{
  namespace
  {
    [[nodiscard]] double safeExp(double x)
    {
      // exp() overflows beyond ~709 for double; clamp keeps us finite.
      return std::exp(std::clamp(x, -700.0, 700.0));
    }

    [[nodiscard]] double safeLogRatio(double num, double den)
    {
      // Used for log-distance weighting; guard against non-positive values.
      if (!(num > 0.0) || !(den > 0.0))
        return 0.0;
      return std::log(num / den);
    }
  } // namespace

  BookImbalanceCalculator::BookImbalanceCalculator(CGEngine& cgEngine, const SigName& outSigName,
      SymbolVenueIndex outSymbolVenueIndex, const SigName& inputCommitSigName, double bookDecay,
      std::size_t maxLevels)
    : CGPublishingNode<muse2::comp::BookImbalanceSignal>(cgEngine, outSigName, outSymbolVenueIndex),
      m_inputCommitSigName(inputCommitSigName),
      m_bookDecay(bookDecay),
      m_maxLevels(maxLevels)
  {
    if (!(m_bookDecay >= 0.0))
      m_bookDecay = 0.0;
  }

  void BookImbalanceCalculator::onInputsSetup()
  {
    m_commitInput = this->template getInput<muse2::comp::PriceBookCommitSignal>(m_inputCommitSigName,
        this->getSymbolVenueIndex());
  }

  void BookImbalanceCalculator::onUpdate()
  {
    if (!m_commitInput.isUpdated())
      return;

    const auto& commitSig = m_commitInput.getValue();

    const auto& books = this->getEngine().getPriceBooks();
    if (this->getSymbolVenueIndex() >= books.size())
      return;
    const auto& book = books[this->getSymbolVenueIndex()];

    const auto& asks = book.get(muse2::BookSide::ASK);
    const auto& bids = book.get(muse2::BookSide::BID);

    if (asks.empty() || bids.empty())
    {
      auto& out = getValueForWriting();
      out.h.time = commitSig.h.time;
      out.bidWeightedSize = std::numeric_limits<double>::quiet_NaN();
      out.askWeightedSize = std::numeric_limits<double>::quiet_NaN();
      out.imbalance = std::numeric_limits<double>::quiet_NaN();
      out.bestBidPx = std::numeric_limits<double>::quiet_NaN();
      out.bestAskPx = std::numeric_limits<double>::quiet_NaN();
      commit();
      return;
    }

    const double topAsk = static_cast<double>(asks.front().price);
    const double topBid = static_cast<double>(bids.front().price);

    double askWeighted = 0.0;
    double bidWeighted = 0.0;

    std::size_t levelCount = 0;
    for (auto it = asks.cbegin(); it != asks.cend(); ++it)
    {
      if (m_maxLevels > 0 && levelCount >= m_maxLevels)
        break;
      const double px = static_cast<double>(it->price);
      const double sz = static_cast<double>(it->size);
      // Log-distance weighting: weight = exp(bookDecay * log(topAsk/px)) = (topAsk/px)^bookDecay
      const double weight = safeExp(m_bookDecay * safeLogRatio(topAsk, px));
      askWeighted += sz * weight;
      ++levelCount;
    }

    levelCount = 0;
    for (auto it = bids.cbegin(); it != bids.cend(); ++it)
    {
      if (m_maxLevels > 0 && levelCount >= m_maxLevels)
        break;
      const double px = static_cast<double>(it->price);
      const double sz = static_cast<double>(it->size);
      // Log-distance weighting: weight = exp(bookDecay * log(px/topBid)) = (px/topBid)^bookDecay
      const double weight = safeExp(m_bookDecay * safeLogRatio(px, topBid));
      bidWeighted += sz * weight;
      ++levelCount;
    }

    const double denom = bidWeighted + askWeighted;
    const double imbalance = (denom > 0.0) ? ((bidWeighted - askWeighted) / denom) : 0.0;

    auto& out = getValueForWriting();
    out.h.time = commitSig.h.time;
    out.bidWeightedSize = bidWeighted;
    out.askWeightedSize = askWeighted;
    out.imbalance = std::clamp(imbalance, -1.0, 1.0);
    out.bestBidPx = topBid;
    out.bestAskPx = topAsk;
    commit();
  }

} // namespace muse2::cg

namespace
{
  muse2::CGNodeVector createFromConfig(muse2::cg::CGEngine& cgEngine, const tinyxml2::XMLElement& config)
  {
    constexpr auto ATTR_OUTPUT_SIGNAL = "OutputSignal";
    constexpr auto ATTR_INPUT_SIGNAL = "InputSignal";
    constexpr auto ATTR_BOOK_DECAY = "BookDecay";
    constexpr auto ATTR_MAX_LEVELS = "MaxLevels";

    std::string outputSignalName = "BookImbalance";
    muse2::XMLConfig::parseAttribute(config, ATTR_OUTPUT_SIGNAL, outputSignalName, std::string("BookImbalance"));

    std::string inputSignalName = "Book";
    muse2::XMLConfig::parseAttribute(config, ATTR_INPUT_SIGNAL, inputSignalName, std::string("Book"));

    double bookDecay = 10.0;
    muse2::XMLConfig::parseAttribute(config, ATTR_BOOK_DECAY, bookDecay, 10.0);
    if (!(bookDecay >= 0.0))
      bookDecay = 0.0;

    uint64_t maxLevels64 = 0;
    muse2::XMLConfig::parseAttribute(config, ATTR_MAX_LEVELS, maxLevels64, uint64_t(0));
    const std::size_t maxLevels = static_cast<std::size_t>(maxLevels64);

    const auto outSigName = muse2::SigName(outputSignalName);
    const auto inSigName = muse2::SigName(inputSignalName);

    const auto symbolVenueCapacity = cgEngine.getEngine().getSymbolTable().getSymbolVenueCapacity();
    muse2::CGNodeVector nodeVector;
    nodeVector.reserve(symbolVenueCapacity);

    for (muse2::SymbolVenueIndex symbolVenueIndex = 0; symbolVenueIndex < symbolVenueCapacity; ++symbolVenueIndex)
    {
      nodeVector.emplace_back(std::make_unique<muse2::cg::BookImbalanceCalculator>(
          cgEngine, outSigName, symbolVenueIndex, inSigName, bookDecay, maxLevels));
    }

    return nodeVector;
  }

  // NOLINTNEXTLINE(cert-err58-cpp)
  REGISTER_CGNODE_BUILDER("CG", "BookImbalanceCalculator", createFromConfig)
}
