#pragma once

#include <cstdint>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//
  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define TRADE_QUAL_XDEFS                                                                                               \
  X(REG, 0, "Regular transaction")                                                                                     \
  X(OSEQ, 1, "Trans is out of sequence")                                                                               \
  X(CANC, 2, "Cancel")                                                                                                 \
  X(LAST_CANC, 3, "This is the last price and it's cancelled")                                                         \
  X(LATE, 4, "Late but in sequence/Sold last late")                                                                    \
  X(CANC_OPN, 5, "This was the open price and it's cancelled")                                                         \
  X(OPEN, 6, "Late report of opening trade and is out of sequence, or set the open")                                   \
  X(CNOL, 7, "Cancel only trade reported")                                                                             \
  X(AUTO, 8, "Transaction was executed electronically")                                                                \
  X(REOP, 9, "Reopen of a previously halted contract")                                                                 \
  X(AJST, 10, "Instrument has been adjusted split, dividend, etc corporate action")                                    \
  X(SPRD, 11, "Spread")                                                                                                \
  X(STDL, 12, "Straddle")                                                                                              \
  X(STPD, 13, "Stopped")                                                                                               \
  X(CSTP, 14, "Cancel stopped transaction")                                                                            \
  X(CMBO, 15, "Trans is the buy of a call and sell of a put")                                                          \
  X(INDEXLS, 16, "Index based on Last Sale")                                                                           \
  X(OPINT_END, 17, "End of Open Interest")                                                                             \
  X(RESUME, 18, "Resume")                                                                                              \
  X(LULD_BAND, 19, "Limit Up/Limit Down price band")                                                                   \
  X(HELD, 20, "Held trade, can be used as last and consolidated")                                                      \
  X(CASH, 21, "Cash trade")                                                                                            \
  X(AVG, 22, "Average price trade")                                                                                    \
  X(SWEEP, 23, "Intermarket Sweep")                                                                                    \
  X(IDTD, 24, "Intraday Trade Detail")                                                                                 \
  X(ELECTION, 25, "CAP Election Trade")                                                                                \
  X(RULES, 26, "Rule 127 NYSE only or rule = 155,AMEX only")                                                           \
  X(NDT, 27, "Next Day Trade")                                                                                         \
  X(SELLER, 28, "DEPRECATED - Seller's price OR more sellers than buyers")                                             \
  X(BUYER, 29, "Buyer's price OR more buyers than sellers")                                                            \
  X(XHOURS, 30, "Extended hours")                                                                                      \
  X(DERIV, 31, "Derivatively Priced")                                                                                  \
  X(OFFICIAL, 32, "Market Center Closing Trade official close price")                                                  \
  X(CROSSED, 33, "Crossed trade including Request For Cross RFC")                                                      \
  X(BARGAIN, 34, "Bargain condition LSE")                                                                              \
  X(BLOCK, 35, "Block trade")                                                                                          \
  X(NOTTOMARK, 36, "Not to mark LSE")                                                                                  \
  X(RELATIVE_BAND, 37, "Relative Price Band")                                                                          \
  X(UNCROSS, 38, "Uncrossing trade")                                                                                   \
  X(PDC, 39, "Previous Day Contra")                                                                                    \
  X(CONTRA, 40, "Contra Trade")                                                                                        \
  X(AIF, 41, "Automated Input facility")                                                                               \
  X(VWAP, 42, "Volume Weighted Average Price")                                                                         \
  X(NETAV, 43, "Net asset values")                                                                                     \
  X(PORTF, 44, "Portfolio trade")                                                                                      \
  X(SETL, 45, "Settlement specified")                                                                                  \
  X(TRD_OPTEX, 46, "Trade option exercised")                                                                           \
  X(SEC_DEL, 47, "Security deleted")                                                                                   \
  X(BUNCHED, 48, "Bunched sale")                                                                                       \
  X(BUNCHED_SOLD, 49, "Bunched sold trades")                                                                           \
  X(ACQ, 50, "Acquisition")                                                                                            \
  X(DISTRIBUTION, 51, "Distribution")                                                                                  \
  X(PRIOR_REF, 52, "Prior reference price")                                                                            \
  X(OPENING_PRINTS, 53, "Opening Prints")                                                                              \
  X(SPLIT, 54, "Split trade")                                                                                          \
  X(YELLOW, 55, "Yellow Flag")                                                                                         \
  X(SSSL, 56, "Stopped Stock - Sold Last")                                                                             \
  X(SSSOS, 57, "Stopped Stock - Sold Out of Sequence")                                                                 \
  X(REOPEN_PRINTS, 58, "Re-Opening Prints")                                                                            \
  X(CLOSING_PRINTS, 59, "Closing Prints")                                                                              \
  X(OVERNIGHT, 60, "Overnight Trade")                                                                                  \
  X(BURST_BSKT, 61, "Burst basket execution")                                                                          \
  X(NRSNDC, 62, "Non-Reg settlement, Next day clearing")                                                               \
  X(LATE_CORR, 63, "Late Correction")                                                                                  \
  X(MID, 64, "Mid price")                                                                                              \
  X(EPHYS, 65, "Exchange for physicals")                                                                               \
  X(INDICATIVE, 66, "Indicative price")                                                                                \
  X(MATCH, 67, "Match Trade")                                                                                          \
  X(VOLATILITY, 68, "Volatility trade")                                                                                \
  X(DELAYED, 69, "Delayed trade")                                                                                      \
  X(NBL, 70, "Non Boardlot")                                                                                           \
  X(MANDCASH, 71, "Mandatory cash")                                                                                    \
  X(OUTSIDE, 72, "Outside system or routed trade")                                                                     \
  X(DDAY, 73, "Trade from a different day")                                                                            \
  X(NONVS, 74, "Non-voting Shares")                                                                                    \
  X(ACCR_INT, 75, "Accrued Interest stock")                                                                            \
  X(RESVS, 76, "Restricted Voting Shares")                                                                             \
  X(USD, 77, "Trading in US dollars")                                                                                  \
  X(SUBVS, 78, "Subordinate Voting Shares")                                                                            \
  X(INT_CROSS, 79, "Internal Cross")                                                                                   \
  X(CONTINGENT, 80, "Contingent Trade")                                                                                \
  X(SETLAST, 81, "Sets the last price")                                                                                \
  X(SPECIAL, 82, "Special Terms Trading")                                                                              \
  X(BASIS, 83, "Basis Trade")                                                                                          \
  X(MOC, 84, "MOC Trade")                                                                                              \
  X(OTC, 85, "Over The Counter")                                                                                       \
  X(SOLDLAST, 86, "Sold last")                                                                                         \
  X(BWRT, 87, "Complex trade with equity leg")                                                                         \
  X(OPNLT, 88, "Open late")                                                                                            \
  X(INBOARD, 89, "Inactive board")                                                                                     \
  X(INISSUER, 90, "Inactive Issue")                                                                                    \
  X(CAPPOOL, 91, "Capital Pool")                                                                                       \
  X(ORDTRADE, 92, "Ordinary Trade [LSE]")                                                                              \
  X(EPOIB, 93, "Estimated price - order imbalance bid")                                                                \
  X(EPOIA, 94, "Estimated price - order imbalance ask")                                                                \
  X(PARTPD_ASK, 95, "Partial paid and ask quotation")                                                                  \
  X(PARTPD_BID, 96, "Partial paid and bid quotation")                                                                  \
  X(RATION_ASK, 97, "Rationed ask quotation")                                                                          \
  X(RATION_BID, 98, "Rationed bid quotation")                                                                          \
  X(ESTIM, 99, "Estimated price")                                                                                      \
  X(CANC_ASK, 100, "Cancelled ask quotation")                                                                          \
  X(CANC_BID, 101, "Cancelled bid quotation")                                                                          \
  X(OPENING, 102, "Opening price")                                                                                     \
  X(FIXING, 103, "Fixing price")                                                                                       \
  X(PAID_ASK, 104, "Paid and ask quotation")                                                                           \
  X(PAID_BID, 105, "Paid and bid quotation")                                                                           \
  X(TAH, 106, "Trading after hours Italy")                                                                             \
  X(AUCTION, 107, "Auction")                                                                                           \
  X(BLOCK_MKT, 108, "Block Market")                                                                                    \
  X(PUT_THRU, 109, "Put through")                                                                                      \
  X(DELTA, 110, "Price delta")                                                                                         \
  X(ACKNOW, 111, "Acknowledged")                                                                                       \
  X(GROUP_CHANGE, 112, "Instrument group changed")                                                                     \
  X(OTCIFCDLY, 113, "OTC Inter Fund Cross - delayed")                                                                  \
  X(OTCLTCOR, 114, "OTC trade late correction")                                                                        \
  X(OTCTRD, 115, "OTC Trade")                                                                                          \
  X(ORDTRDDLY, 116, "Ordinary Trade delayed publication")                                                              \
  X(NEGTRD, 117, "Negotiated Trade")                                                                                   \
  X(NEGTRDDLY, 118, "Negotiated Trade - delayed")                                                                      \
  X(SILTCOR, 119, "SI Trade Late correction")                                                                          \
  X(SITRD, 120, "SI Trade")                                                                                            \
  X(SITRDLY, 121, "SI Trade - delayed")                                                                                \
  X(OTCTRDDLY, 122, "OTC Trade - delayed")                                                                             \
  X(STKOPT, 123, "Stock Option Trade")                                                                                 \
  X(DELTA_NEUTRAL, 124, "DeltaNeutral EMDS")                                                                           \
  X(HALTED, 125, "Trading Halted")                                                                                     \
  X(XHOURS_OSEQ, 126, "Extended hours Sold out of sequence")                                                           \
  X(TTE, 127, "Trade Through Exempt")                                                                                  \
  X(SPIM, 128, "Stopped Intermarket")                                                                                  \
  X(BNMT, 129, "Benchmark")                                                                                            \
  X(PROFESSIONAL, 130, "Professional Trade")                                                                           \
  X(AAT, 131, "Asset Allocation Trade")                                                                                \
  X(EXSWAP, 132, "Exchange For Swap Trade")                                                                            \
  X(BEST, 133, "Best Trade Price")                                                                                     \
  X(SYS_PRICED_LEG, 134, "System Priced Leg ICE")                                                                      \
  X(GLOBEX, 135, "Assigned Price by CME Globex")                                                                       \
  X(EX_PIT, 136, "Ex-Pit Trade")                                                                                       \
  X(SYS_PRICED_CRACK_LEG, 137, "System Price Crack Spread Leg ICE")                                                    \
  X(BILAT_OFF_EXCHG, 138, "Bilateral Off-Exchange TradeICE")                                                           \
  X(NG_EPHYS_EXSWAP, 139, "NG EFP/EFS Trade ICE")                                                                      \
  X(CCX_EPHYS, 140, "CCX EFP Trade ICE")                                                                               \
  X(EXRISK, 141, "EFR Trade")                                                                                          \
  X(AGAINST_ACTUAL, 142, "Against Actual Trade")                                                                       \
  X(GUARANTEED_CROSS, 143, "Guaranteed Cross")                                                                         \
  X(EXTERNAL_MATCH, 144, "External Match Trade")                                                                       \
  X(EXEC_AT_PRICE, 145, "Executed at price")                                                                           \
  X(HIDDEN, 146, "Hidden trade")                                                                                       \
  X(BUY_SIDE, 147, "Buy-side order")                                                                                   \
  X(SELL_SIDE, 148, "Sell-side order")                                                                                 \
  X(OPEN_CROSS, 149, "Opening cross")                                                                                  \
  X(CLOSE_CROSS, 150, "Closing cross")                                                                                 \
  X(INTRADAY_CROSS, 151, "Intraday/Post-close cross")                                                                  \
  X(IPO_HALT_CROSS, 152, "IPO/HALT cross")                                                                             \
  X(EMC_CROSS, 153, "Emergency Market Condition cross")                                                                \
  X(INTERNAL, 154, "Internal")                                                                                         \
  X(CASH_STL, 155, "Settlement in cash")                                                                               \
  X(CASH_STL_TODAY, 156, "Settlement in cash today")                                                                   \
  X(DELAY, 157, "Delayed delivery")                                                                                    \
  X(NONNET, 158, "Non-net")                                                                                            \
  X(NATIONAL, 159, "National Cross Execution to be considered for NBBO")                                               \
  X(AS_OF_TRADE, 160, "As-Of Trade previously unreported trade")                                                       \
  X(IMPLIED, 161, "Execution of implied orders")                                                                       \
  X(HALT_NWS_PEND, 162, "Halt because news is pending")                                                                \
  X(HALT_NWS_DIS, 163, "Halt because news has been disseminated")                                                      \
  X(HALT_RNWS_PEND, 164, "Halt because related security news is pending")                                              \
  X(HALT_RNWS_DIS, 165, "Halt because related security news has been disseminated")                                    \
  X(HALT_ETF, 166, "Halt ETF")                                                                                         \
  X(HALT_INFO_REQ, 167, "Halt due to information requested by listing market")                                         \
  X(HALT_NONCOM, 168, "Halt due to noncompliance")                                                                     \
  X(HALT_NOTCUR, 169, "Halt because required filings are not current")                                                 \
  X(HALT_SUSP, 170, "Halt because trading has been suspended by market regulators")                                    \
  X(HALT_EMA, 171, "Regulatory halt due to extraordinary market activity")                                             \
  X(HALT_REG, 172, "Halt due to a regulatory concern")                                                                 \
  X(HALT_OPER, 173, "Halt due to market center operations")                                                            \
  X(HALT_IPO_NYT, 174, "Halt due to IPO issue not yet trading")                                                        \
  X(HALT_ACT, 175, "Halt due to corporate action")                                                                     \
  X(HALT_NOQ, 176, "Halt because current quotation not available")                                                     \
  X(HALT_PRICE_BREAK, 177, "Halt due to trade outside of the allowed limits")                                          \
  X(HALT_DISABLED, 178, "Halt because orderbook disabled")                                                             \
  X(HALT_MARKETPLACE, 179, "Halt due to marketplace decision")                                                         \
  X(RESUME_NWS, 180, "Resume after a news-related halt")                                                               \
  X(RESUME_FIL_RES, 181, "Resume because filing requirements has been satisfied/resolved")                             \
  X(RESUME_FIL_CUR, 182, "Resume because filing requirements have been met")                                           \
  X(RESUME_NONWS, 183, "Resume because expected news did not materialize")                                             \
  X(RESUME_QUALRES, 184, "Resume because qualifications has been reviewed/resolved")                                   \
  X(RESUME_QUALMAINT, 185, "Resume because qualification maintenance requirements have been met")                      \
  X(RESUME_REG, 186, "Resume because regulatory halt has ended")                                                       \
  X(RESUME_ISSUE, 187, "Resume because issue has begun trading")                                                       \
  X(RESUME_NEW_ISSUE, 188, "Resume because new issue has begun trading")                                               \
  X(RESUME_IPO_RELEASED, 189, "Resume because IPO issue is open for quotation")                                        \
  X(RESUME_IPO_WE, 190, "Resume because IPO positioning window has been extended")                                     \
  X(PRICE_VAR, 191, "Price Variation")                                                                                 \
  X(LOCAL_OSEQ, 192, "Message received locally out-of-sequence")                                                       \
  X(HALT_SSVTP, 193, "Regulatory halt due to single-stock volatility trading pause")                                   \
  X(SHORT_RESTRICT, 194, "Short-sale restriction in effect")                                                           \
  X(FLUX, 195, "Halt due to Order Influx")                                                                             \
  X(ORD_IMB, 196, "Halt due to Order Imbalance or One or both sides of book empty")                                    \
  X(EQUIP, 197, "Halt due to equipment changeover")                                                                    \
  X(SUB_PENNY, 198, "Halt due to Sub-penny trading")                                                                   \
  X(HALT_DUE_RS, 199, "Halt due to related security")                                                                  \
  X(HALT_IVC, 200, "Halt In View of Common")                                                                           \
  X(HALT_NO_NR, 201, "Halt No Open/No Resume")                                                                         \
  X(HALT_AS_OF, 202, "Halt As of Update")                                                                              \
  X(POVERFLOW, 203, "Price field overflow")                                                                            \
  X(BUST_ADJUST, 204, "Bust/Adjust trades")                                                                            \
  X(IMP_SPREAD_AT_OPEN, 205, "Implied Spread At Market Open")                                                          \
  X(DARK_MIDPOINT, 206, "Trade occurred at the Dark Pool Midpoint")                                                    \
  X(CHIDELTA, 207, "Chi-Delta Trade")                                                                                  \
  X(RFQ, 208, "Request For Quote")                                                                                     \
  X(NEGCFD_CURR, 209, "Negotiated CFD trade at Current Price")                                                         \
  X(DIVIDEND, 210, "Ex/Cum Dividend")                                                                                  \
  X(PRE_MARKET, 211, "Pre-Market Pricing Information")                                                                 \
  X(OPEN_SETTLE, 212, "Opening Settlement Price")                                                                      \
  X(CALC_PRICE, 213, "Calculated trade price")                                                                         \
  X(ALGORITHMIC, 214, "Algorithmic trade")                                                                             \
  X(DUPLICATIVE, 215, "Duplicative trade report")                                                                      \
  X(PAID, 216, "Forex paid")                                                                                           \
  X(GIVEN, 217, "Forex given")                                                                                         \
  X(LOW_FROM_ASK, 218, "Ask price lower than current Low")                                                             \
  X(HIGH_FROM_BID, 219, "Bid price higher than current High")                                                          \
  X(BCLEAR, 220, "Bclear wholesale clearing service")                                                                  \
  X(CABINET, 221, "Cabinet price")                                                                                     \
  X(COMBO, 222, "Combo trade")                                                                                         \
  X(CLOSE_HIGH, 223, "High range of closing quotation")                                                                \
  X(CLOSE_LOW, 224, "Low range of closing quotation")                                                                  \
  X(CHANGING_TRANSACTION, 225, "Changing transaction")                                                                 \
  X(FAST, 226, "Fast or erratic market")                                                                               \
  X(EXCHANGE_GRANTED1, 227, "Exchange Granted = 1,        ")                                                           \
  X(EXCHANGE_GRANTED2, 228, "Exchange Granted = 2,        ")                                                           \
  X(EXCHANGE_OPTIONS, 229, "Exchange of options")                                                                      \
  X(FREEZE, 230, "Freeze")                                                                                             \
  X(MARKET_SUPERVISION, 231, "Market supervision trade")                                                               \
  X(POST_CLOSE, 232, "Market activity after close or suspension of a contract")                                        \
  X(PRE_CLOSE, 233, "Pre-close")                                                                                       \
  X(REVISE_CLOSE, 234, "Revised closing range price")                                                                  \
  X(REVISE_OPEN, 235, "Revised opening range price")                                                                   \
  X(RESUME_HIGH, 236, "High range of resume quotation")                                                                \
  X(RESUME_LOW, 237, "Low range of resume quotation")                                                                  \
  X(VALUATION, 238, "Valuation trade")                                                                                 \
  X(RESTRICTED_OPEN, 239, "Restricted open")                                                                           \
  X(SHORT_SALE, 240, "Short Sale")                                                                                     \
  X(BISO, 241, "Buy In - Sell Out")                                                                                    \
  X(THEO, 242, "Theoretical price or auction price")                                                                   \
  X(FORCED, 243, "Forced price")                                                                                       \
  X(OFF_BOOK, 244, "Off Book Trade/Execution")                                                                         \
  X(EOD_ROLL, 245, "End-of-day Roll")                                                                                  \
  X(GENERATED, 246, "Trade Action Qual/Synthetic")                                                                     \
  X(ICEBERG, 247, "A trade filled from an Iceberg or Hidden order.")                                                   \
  X(MWCB_LEVEL1, 248, "Market-wide circuit breaker level = 1,         transition")                                     \
  X(MWCB_LEVEL2, 249, "Market-wide circuit breaker level = 2,         transition")                                     \
  X(MWCB_LEVEL3, 250, "Market-wide circuit breaker level = 3,         transition")                                     \
  X(RI_B, 251, "Retail interest on Bid Quote")                                                                         \
  X(RI_O, 252, "Retail interest on Offer Quote")                                                                       \
  X(RI, 253, "Retail Interest on Bid and Offer Quote")                                                                 \
  X(MAX, 254, "Max defined value")                                                                                     \
  X(INVAL, 255, "Invalid")

  enum class TradeQual : uint8_t
  {
  // NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define X(name, val, cmnt) name = (val),
    TRADE_QUAL_XDEFS
#undef X
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2
