#pragma once

#include "NodeBase.hpp"

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//


  using SigGroupCallback = std::function<void(SymbolVenueIndex, const std::vector<SigPtr>&)>;

  //------------------------------------------------------------------------------------------------------------------//

  class GroupNodeBase : public NodeBase
  {
  public:
    static constexpr auto ELEM_INPUT_GROUP = "InputGroup";

    // Group
    enum class GroupTrigger
    {
      ON_FILL,
      ON_SIGNAL
    };
    enum GroupOpts : uint16_t
    {
      GROUPOPT_CLEAR_ON_DUP = 0b00000001,
      GROUPOPT_DONT_CLEAR_AFTER_CALLBACK = 0b00000010
    };

    struct GroupParams
    {
      std::vector<SigName> sigNames;
      uint16_t optBitmap;
      GroupTrigger trigger;
      SigName triggerSig;
    };

    GroupNodeBase(Engine& engine, const tinyxml2::XMLElement& config) : NodeBase(engine, config) {}

  protected:
    struct SigGroup
    {
      explicit SigGroup(std::size_t size) : signals(size) {}
      SigGroup(const SigGroup& o) = delete;
      SigGroup(SigGroup&& o) noexcept : signals(std::move(o.signals)), filled(o.filled) {}
      ~SigGroup() = default;

      SigGroup& operator=(const SigGroup&) = delete;
      SigGroup& operator=(SigGroup&&) = delete;

      std::vector<SigPtr> signals;
      uint32_t filled = 0;
      util::SpinMutex mutex;

      void clear();
      void addSignal(std::size_t index, const SigPtr& sigPtr)
      {
        if (!signals[index])
          filled++;

        signals[index] = sigPtr;
      }

      bool isFilled() const { return filled == signals.size(); }
    };

    GroupParams parseSignalGroup(const std::string_view& elemName = ELEM_INPUT_GROUP) const;

    void subscribeGroup(GroupTrigger groupTrigger, const SigTypes& sigTypes, const SigNames& sigNames,
        const SigGroupCallback& sigGroupCallback, const BadSignalCallback& badSignalCallback, uint16_t optBitmap = 0,
        const SigName& triggerSig = SigName());
    void subscribeGroup(GroupTrigger groupTrigger, const SigNames& sigNames, const SigTypes& sigTypes,
        const SigGroupCallback& sigGroupCallback, uint16_t optBitmap = 0, const SigName& triggerSig = SigName())
    {
      subscribeGroup(groupTrigger, sigTypes, sigNames, sigGroupCallback, BadSignalCallback(), optBitmap, triggerSig);
    }

    void subscribeGroup(const SigType& sigType, const GroupParams& groupParams,
        const SigGroupCallback& sigGroupCallback, const BadSignalCallback& badSignalCallback);

  private:
    SigGroupCallback m_sigGroupCallback;
    // Group subscriptions
    GroupTrigger m_groupTrigger;
    uint16_t m_groupOpts = 0;
    SigNames m_groupSigNames;
    std::vector<SigGroup> m_groupInfos;
    util::SpinMutex m_groupMutex;

    void initGroupInfos();

    void onSignal(std::size_t index, SymbolVenueIndex symbolVenueIndex, const SigPtr& sigPtr);

    void onGroupTrigger(SymbolVenueIndex symbolIndex); // TEMP
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define MEMBER_SIGNAL_GROUP_CB(cb) [this](SymbolVenueIndex s, const std::vector<SigPtr>& v) { this->cb(s, v); }
