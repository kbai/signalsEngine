#pragma once

#include "MarketData.hpp"

#include <Muse2/Util/Misc.hpp>
#include <Muse2/Util/Opt.hpp>

#include <gsl/gsl_assert>

namespace muse2
{

  struct SBBOConstitIndexTraits
  {
    using ValueType = uint16_t;
    static constexpr ValueType UNDEFINED_VALUE = std::numeric_limits<ValueType>::max();
  };

  using SBBOConstitIndex = util::ArithmeticTypeWrapper<SymbolIndexTraits>;

  /**
   * SBBO logic implementation
   *
   * Calculates current SBBO value for multiple BBO feeds.   *
   * Instance can keep no more than @ref CONSTIT_CAPACITY constituents
   *
   * @tparam CONSTIT_CAPACITY - maximum size of internal storage for feed information
   */
  template <SBBOConstitIndex::ValueType T_CONSTIT_CAPACITY>
  class SBBO
  {
  public:
    constexpr static std::size_t CONSTIT_CAPACITY = T_CONSTIT_CAPACITY;

    using ConstitArray = std::array<bool, T_CONSTIT_CAPACITY>;

    /**
     * Ctor
     *
     * @param constitCount - number of active feeds. Should be no more than T_CONSTIT_CAPACITY
     * @param enabledConstit - array with enabled SBBO constituents. Class keeps it as reference (for cache efficiency)
     * and access to this array inside the class is not synchronized. Before changing any entry of this array please make
     * sure that no one method of this class will be called.
     *
     * After changing <code>enabledConstit</code> array, @ref recalculate method must be called
     */
    explicit SBBO(SBBOConstitIndex constitCount, const ConstitArray& enabledConstit)
      : m_constitCount(constitCount), m_constitEnabled(enabledConstit)
    {
      Expects(m_constitCount > 0 && m_constitCount <= T_CONSTIT_CAPACITY);

      std::for_each(m_constitTob.begin(), m_constitTob.end(),
          [](auto& a) { std::for_each(a.begin(), a.end(), [](auto& aa) { aa.size = INVALID_SIZE; }); });
    }

    const std::array<PriceSize, 2>& getSbbo() const { return m_sbbo; }

    /**
     * Force to recalculate SBBO value
     *
     * This method must be called after changes in the external <code>enabledConstit</code> array with list of active
     * feeds
     * @return true if sbbo value was changed
     */
    bool recalculate()
    {
      if (_unlikely(!m_published && m_initConstitCount == m_constitCount))
      {
        rescanSideSbbo(BookSide::BID);
        rescanSideSbbo(BookSide::ASK);
        m_published = true;
        return true;
      }

      if (_likely(m_initConstitCount == m_constitCount))
      {
        const auto oldSbbo = getSbbo();

        rescanSideSbbo(BookSide::BID);
        rescanSideSbbo(BookSide::ASK);

        const auto& newSbbo = getSbbo();

        return (not(oldSbbo[util::toUnderlying(BookSide::BID)] == newSbbo[util::toUnderlying(BookSide::BID)]
            && oldSbbo[util::tolying(BookSide::ASK)] == newSbbo[util::toUnderlying(BookSide::ASK)]));
      }

      rescanSideSbbo(BookSide::BID);
      rescanSideSbbo(BookSide::ASK);
      return false;
    }

    bool updateConstit(SBBOConstitIndex constitIndex, const PriceSize& bid, const PriceSize& ask)
    {
      Expects(constitIndex < m_constitCount);

      bool ret = false;

      if (_unlikely(m_constitTob[0][constitIndex].size == INVALID_SIZE))
      {
        m_initConstitCount++;
        updateConstitSide(constitIndex, BookSide::BID, bid);
        updateConstitSide(constitIndex, BookSide::ASK, ask);
        if (m_initConstitCount == m_constitCount)
          ret = m_constitEnabled[constitIndex];
      }
      else
      {
        bool bidNeedUpdate = updateConstitSide(constitIndex, BookSide::BID, bid);
        bool askNeedUpdate = updateConstitSide(constitIndex, BookSide::ASK, ask);
        ret = (m_initConstitCount == m_constitCount) && m_constitEnabled[constitIndex]
            && (bidNeedUpdate || askNeedUpdate);
      }

      if (_unlikely(!m_published))
        m_published = ret;

      return ret;
    }

    bool isEnabled(SBBOConstitIndex constitIndex) const
    {
      Expects(constitIndex < m_constitCount);

      return m_constitEnabled[constitIndex];
    }

    SBBOConstitIndex getConstitCount() const { return m_constitCount; }

  private:
    const SBBOConstitIndex m_constitCount = 0;
    SBBOConstitIndex m_initConstitCount = 0;

    using ConstitSideTOB = std::array<PriceSize, T_CONSTIT_CAPACITY>;
    std::array<ConstitSideTOB, 2> m_constitTob;
    std::array<PriceSize, 2> m_sbbo;
    const ConstitArray& m_constitEnabled;
    bool m_published = false;

    bool updateConstitSide(SBBOConstitIndex constitIndex, BookSide bookSide, const PriceSize& newPs)
    {
      const auto bookSideN = util::toUnderlying(bookSide);
      auto& curPs = m_constitTob[bookSideN][constitIndex];
      auto& sbbo = m_sbbo[bookSideN];
      const auto constitEnabled = m_constitEnabled[constitIndex];
      bool sbboUpdated = false;

      if (newPs == curPs)
        return false;

      if (!sbbo.price.ok() || (newPs.size && PRICE_COMPARATORS[bookSideN](newPs.price, sbbo.price)))
      {
        // New price is better than current SBBO
        curPs = newPs;

        if (_likely(constitEnabled))
        {
          sbbo = newPs;
          sbboUpdated = true;
        }
      }
      else if (newPs.price == sbbo.price)
      {
        // New price is equal to SBBO
        if (_likely(constitEnabled) && curPs.price == sbbo.price)
        {
          sbbo.size -= curPs.size;
          sbbo.orderCount -= curPs.orderCount;
        }

        curPs = newPs;

        if (_likely(constitEnabled))
        {
          sbbo.size += newPs.size;
          sbbo.orderCount += newPs.orderCount;
          sbboUpdated = true;
        }
      }
      else
      {
        if (curPs.price == sbbo.price)
        {
          if (_likely(constitEnabled))
          {
            sbbo.size -= curPs.size;
            sbbo.orderCount -= curPs.orderCount;
          }

          curPs = newPs;

          if (_likely(constitEnabled))
          {
            if (!sbbo.size)
              rescanSideSbbo(bookSide);

            sbboUpdated = true;
          }
        }
        else
        {
          curPs = newPs;
        }
      }

      return sbboUpdated;
    }

    void rescanSideSbbo(BookSide bookSide)
    {
      const auto bookSideN = util::toUnderlying(bookSide);

      auto& sbbo = m_sbbo[bookSideN];

      sbbo = PriceSize(WORST_PRICES[bookSideN], 0, 0);

      auto& curPs = m_constitTob[bookSideN];

      for (SBBOConstitIndex i = 0; i < m_constitCount; i++)
      {
        if (_likely(m_constitEnabled[i] && curPs[i].size != 0 && curPs[i].size != INVALID_SIZE))
        {
          if (PRICE_COMPARATORS[bookSideN](curPs[i].price, sbbo.price))
          {
            sbbo = curPs[i];
          }
          else if (sbbo.price == curPs[i].price)
          {
            sbbo.size += curPs[i].size;
            sbbo.orderCount += curPs[i].orderCount;
          }
        }
      }

      if (_unlikely(sbbo.size == 0))
        sbbo.price = Price::UNDEFINED;
    }
  };
} // namespace muse2