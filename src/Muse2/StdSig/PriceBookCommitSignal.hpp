#pragma once

#include <Muse2/Common/PriceBookLVC.hpp>
#include <Muse2/Common/Signal.hpp>

#include <string>
#include <vector>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  struct PriceBookCommitSignal : public ScalarSignal<PriceBookCommitSignal>
  {
    static constexpr SigType TYPE = "Book";
    static constexpr SigVersion VERSION = 0;
    static const SigTypeID TYPE_ID;
    inline static const SigCSVHeadersList CSV_HEADERS = {"SeqNo", "TrackLevelSeqNo", "TopChangedLevel"};

    static std::vector<std::string> getCsvHeaders(const SigDims&)
    {
      return std::vector<std::string>(CSV_HEADERS.begin(), CSV_HEADERS.end());
    }

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    explicit PriceBookCommitSignal(NanoTimestamp time = {}) : h(TYPE_ID, time, sizeof(PriceBookCommitSignal)) {}

    PriceBookCommitSignal(
        NanoTimestamp time, PriceBookSeqNo seqNo, PriceBookSeqNo trackLevelsSeqNo, BookSize topChangedLevel)
      : h(TYPE_ID, time, sizeof(PriceBookCommitSignal)),
        seqNo(seqNo),
        trackLevelsSeqNo(trackLevelsSeqNo),
        topChangedLevel(topChangedLevel)
    {}

    SigHeader h;
    PriceBookSeqNo seqNo;
    PriceBookSeqNo trackLevelsSeqNo;
    BookSize topChangedLevel;
  };

  static_assert(IsSignal_v<PriceBookCommitSignal>);
  static_assert(
      std::is_standard_layout_v<PriceBookCommitSignal> && std::is_trivially_copyable_v<PriceBookCommitSignal>);

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::comp
