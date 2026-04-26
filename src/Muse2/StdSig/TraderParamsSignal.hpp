#pragma once

#include <Muse2/Common/Signal.hpp>
#include <Muse2/Common/StringID.hpp>

#include <cstdint>
#include <string>
#include <vector>

namespace muse2::comp
{
  struct TraderParamKeyStringIDTraits
  {
    static constexpr std::size_t MAX_LEN = 31;
  };

  using TraderParamKey = muse2::StringID<TraderParamKeyStringIDTraits>;

  // Key/value params snapshot emitted by Trader for KDB publishing.
  // Intended KDB columns (via KdbPublisher common fields + KdbTraits):
  //   ts: timestamp/timespan, symbol: symbol, params: dict
  struct TraderParamsSignal : public ScalarSignal<TraderParamsSignal>
  {
    using ValueType = double;

    static constexpr SigType TYPE = "TrParams";
    static const SigTypeID TYPE_ID;

    static constexpr std::size_t MAX_PARAMS = 32;

    static std::vector<std::string> getCsvHeaders(const SigDims&) { return {"params"}; }

    static void prettyPrint(std::ostream& os, const SigHeader& sig);
    static void csvPrint(std::ostream& os, const SigHeader& sig);

    SigHeader h;

    uint8_t count{0};
    uint8_t _pad0{0};
    uint16_t _pad1{0};

    TraderParamKey keys[MAX_PARAMS]{};
    ValueType values[MAX_PARAMS]{};

    explicit TraderParamsSignal(NanoTimestamp time = {}) : h(TYPE_ID, time, sizeof(TraderParamsSignal)) {}

    bool addParam(const TraderParamKey& key, ValueType value)
    {
      if (count >= MAX_PARAMS)
        return false;
      keys[count] = key;
      values[count] = value;
      ++count;
      return true;
    }
  };

  static_assert(IsSignal_v<TraderParamsSignal>);
  static_assert(std::is_standard_layout_v<TraderParamsSignal> && std::is_trivially_copyable_v<TraderParamsSignal>);

} // namespace muse2::comp
