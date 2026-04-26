#include "muse2_rates/cgnode/ShortTermInterestRateCurve/CurveWorker.hpp"
#include "muse2_rates/cgnode/ShortTermInterestRateCurve/CurveBuilder.hpp"

#include "Muse2/Engine/Controller.hpp"

#define CATCH_CONFIG_MAIN
#include <catch2/catch.hpp>
#include <catch2/catch_reporter_sonarqube.hpp>
#include <catch2/catch_reporter_teamcity.hpp>

#include "mkl.h"
#include "mkl_types.h"

#include <tuple>

using muse2::Clock;
using muse2::Controller;
using muse2::Engine;
using muse2::StartupMode;
using muse2::SymbolVenueIndex;
using muse2::XMLConfig;
using muse2::cg::CGEngine;
using muse2::comp::BBOSignal;
using muse2::comp::TStatusSignal;
using muse2_rates::cgnode::short_term_interest_rate_curve::CurveWorker;

TEST_CASE("ValGrindReproduce_mkl_sparse_d_create_coo", "[cgnode]")
{
  // E.g. Valgrind memleak stack
  //==30918==    at 0x4C29F33: malloc (vg_replace_malloc.c:309)
  //==30918==    by 0xCA9593: mm_account_ptr_by_tid..0  ...
  //==30918==    by 0xCA8C69: mkl_serv_malloc ...
  //==30918==    by 0x843D4F: mkl_sparse_d_create_coo_i4_avx2 ...

  constexpr auto DIAG_SIZE = 2;
  MKL_INT rowDiag[DIAG_SIZE] = {0, 1};       // NOLINT
  MKL_INT columnDiag[DIAG_SIZE] = {0, 1};    // NOLINT
  double valuesDiag[DIAG_SIZE] = {100, 101}; // NOLINT

  sparse_matrix_t coo{};
  sparse_status_t status{SPARSE_STATUS_SUCCESS};
  status = mkl_sparse_d_create_coo(
      &coo, SPARSE_INDEX_BASE_ZERO, DIAG_SIZE, DIAG_SIZE, DIAG_SIZE, rowDiag, columnDiag, valuesDiag); // NOLINT
  REQUIRE(status == SPARSE_STATUS_SUCCESS);                                                            // NOLINT

  status = mkl_sparse_destroy(coo);
  REQUIRE(status == SPARSE_STATUS_SUCCESS); // NOLINT

  mkl_free_buffers();
}

TEST_CASE("ValGrindReproduce_LAPACKE_dsytrf", "[cgnode]")
{
  // E.g. Valgrind memleak stack
  // ==33184==    at 0x4C29F33: malloc (vg_replace_malloc.c:309)
  // ==33184==    by 0xCA9373: mm_account_ptr_by_tid..0 ...
  // ==33184==    by 0xCA8A49: mkl_serv_malloc ...
  // ==33184==    by 0x57AF58: LAPACKE_dsytrf ..

  // Solve a x = d using LAPACKE_dsytrf and LAPACKE_dsytrs
  //-------------------------------------------------------
  constexpr auto DIM = 1;
  double valuesA[DIM * DIM] = {5}; // NOLINT
  double valuesD[DIM] = {10};      // NOLINT
  int ipiv[DIM];                   // NOLINT
  lapack_int errorCode;

  errorCode = LAPACKE_dsytrf(LAPACK_ROW_MAJOR, 'L', DIM, valuesA, DIM, ipiv); // NOLINT
  REQUIRE(errorCode == 0);                                                    // NOLINT

  errorCode = LAPACKE_dsytrs(LAPACK_ROW_MAJOR, 'L', DIM, 1, valuesA, DIM, ipiv, valuesD, 1); // NOLINT
  REQUIRE(errorCode == 0);                                                                   // NOLINT
  REQUIRE(std::abs(gsl::at(valuesD, 0) - 2.0) < 1e-11);                                      // NOLINT

  mkl_free_buffers();
}

std::vector<double> g_globalMuse2RatesCurveValues;
std::vector<double> g_globalMuse2RatesLiqMidValues;
template <typename TThrottler = muse2::cg::NonThrottler>
class CurveTestNode final : public muse2::cg::ThrottledPublishingNode<TThrottler>
{
public:
  CurveTestNode(muse2::cg::CGEngine& cgEngine, const muse2::SigName& sigName, muse2::SymbolVenueIndex symbolVenueIndex,
      double& value1, double& value2, TThrottler&& throttler = {})
    : muse2::cg::ThrottledPublishingNode<TThrottler>(cgEngine, sigName, symbolVenueIndex, std::move(throttler)),
      m_value1{value1},
      m_value2(value2)
  {}

  void start() final {}
  void preStop() final {}
  void stop() final {}

  ~CurveTestNode() final = default;
  CurveTestNode(const CurveTestNode& /*o*/) = delete;
  CurveTestNode(CurveTestNode&& /*o*/) noexcept = delete;
  CurveTestNode& operator=(const CurveTestNode& /*o*/) = delete;
  CurveTestNode& operator=(CurveTestNode&& /*o*/) noexcept = delete;

  void onInputsSetup() final
  {
    auto inputSigName1 = muse2::SigName("STIRCurveValue");
    m_input1 = this->template getInput<muse2::comp::FloatSignal>(inputSigName1, this->getSymbolVenueIndex());

    auto inputSigName2 = muse2::SigName("STIRLiquidityMid");
    m_input2 = this->template getInput<muse2::comp::FloatSignal>(inputSigName2, this->getSymbolVenueIndex());

    m_value1 = CurveWorker::INVALID_VALUE;
    m_value2 = CurveWorker::INVALID_VALUE;
  }

  void onUpdate() final
  {
    if (m_input1.isUpdated())
    {
      m_value1 = m_input1.getValue().value;
    }

    if (m_input2.isUpdated())
    {
      m_value2 = m_input2.getValue().value;
    }
  }

private:
  double& m_value1;
  double& m_value2;
  muse2::cg::Input<muse2::comp::FloatSignal> m_input1;
  muse2::cg::Input<muse2::comp::FloatSignal> m_input2;
};

TEST_CASE("CurveWorkerTest", "[cgnode]")
{
  constexpr auto XML = R"(
<Muse2 TimeZone='America/New_York' Symbology='EDVirt' RunDate='2021-01-15' BulletTime='yes'>
  <Tables>
    <Table Name='VirtualSymbols' Index='SymbolVenue' Log='yes'>
      <CSV File='@/config/EDVirtualSymbolsCurve.csv' Columns='Symbol:string,SymbolType:string,Weights:string'/>
    </Table>
    <Table Name='SymbolMap' Log='yes'>
      <CSV File='@/config/SymbolMappingCurve-2021-01-15.csv' Columns='sym:string,RealSymbol:string'/>
    </Table>
    <Table Name='StaticData' Index='SymbolVenue' Log='yes' Symbology='ETS' ExpandSymbolTable='false'>
      <CSV File='@/config/StaticDataCurve-2021-01-15.csv' Columns='sym:string,TickSize:double,ClosePrice:double'/>
    </Table>
  </Tables>

  <SymbolTable>
    <Symbols Table='VirtualSymbols:Symbol'/>
  </SymbolTable>

  <SymConverters>
    <SymConverter From='EDVirt' To='ETS'>
      <TableBased Table='SymbolMap:sym,RealSymbol'/>
    </SymConverter>
    <SymConverter FETS'>
      <TableBased Table='SymbolMap:sym,RealSymbol'/>
    </SymConverter>
    <SymConverter From='ETS' To='EDVirt'>
      <TableBased Table='SymbolMap:RealSymbol,sym'/>
    </SymConverter>
  </SymConverters>
</Muse2>
)";

  constexpr auto XML_WORKER = R"(
<rates:ShortTermInterestRateCurve
    _CPU='17'
    _SignificantChangeThreshold='0.00001'
    TickSizesTable='StaticData:TickSize'
    ClosePricesTable='StaticData:ClosePrice'
    WeightsTable='VirtualSymbols:Weights'
    IncludePacksBundlesInput='yes'
    NumReportIterations='500000000'
    LogCurveValues='no'/>
)";

  // clang-format off
  std::vector<double> bidPrices = {
99.815000,99.820000,99.810000,99.775000,99.800000,99.785000,99.760000,99.705000,99.695000,99.615000,99.460000,99.380000,99.300000,99.205000,99.115000,99.025000,98.940000,98.860000,98.780000,98.690000,-1.000000,0.000000,0.500000,4.000000,4.500000,3.500000,1.500000,2.000000,1.000000,-3.000000,3.500000,2.500000,-1.000000,1.500000,5.000000,1.000000,3.500000,2.000000,7.000000,9.500000,7.500000,5.500000,10.500000,9.000000,6.500000,1.000000,16.500000,14.500000,8.500000,7.500000,30.000000,24.500000,23.500000,15.500000,32.000000,31.000000,23.000000,7.500000,39.000000,31.500000,15.500000,8.000000,41.000000,25.000000,17.500000,9.000000,34.500000,26.500000,18.500000,9.000000,35.500000,27.500000,18.000000,9.000000,35.500000,26.000000,17.000000,8.000000,34.000000,25.000000,16.000000,8.000000,33.000000,24.000000,16.000000,8.000000,33.000000,25.000000,16.500000,8.500000,-2.000000,-1.000000,-10.000000,-3.000000,5.000000,-13.500000,6.000000,-3.000000,-25.500000,-4.500000,-9.500000,-25.500000,-1.000000,-3.500000,-29.000000,-4.000000,-1.500000,-24.500000,4.500000,-17.000000,-4.500000,-7.000000,-14.500000,-4.000000,-8.000000,7.000000,3.500000,7.500000,5.000000,6.500000,-1.000000,-2.500000,1.000000,-1.500000,-0.500000,2.500000,0.000000,1.000000,0.000000,1.500000,0.500000,0.500000,-0.500000,-1.000000,-0.500000,-0.500000,0.000000,-0.250000,-0.250000,1.250000,2.250000,-0.250000,0.250000,0.750000,1.250000
  };

  std::vector<uint32_t> bidSizes = {
77786,69489,79192,101049,64759,5469,9524,2932,7168,3044,1045,5862,878,554,576,84,1026,934,239,2099,22469,24704,130635,1588,1796,59043,3366,540,4914,54716,2897,2329,7104,8029,4121,9845,16396,76342,1991,4953,42790,65130,8440,790,18916,2974,18989,2909,40928,71823,3735,366,495,2023,1909,1700,9306,2234,9638,1458,28625,37883,206,6386,15231,56541,214,11505,278,5664,9693,176,1267,1671,1894,5307,1086,4906,3645,4255,5802,2572,8430,5980,10192,2133,1281,531,1319,1576,3466,303,3959,3032,3353,164,2447,297,123,633,2619,176,13249,5254,82,3490,1612,123,2257,255,1204,724,786,570,846,1102,1112,1811,1762,84,535,148,123,9132,246,162,2720,524,119,1121,10468,205,3551,914,2561,557,0,463,93,73,118,236,61,13,4
  };

  std::vector<double> askPrices = {
99.820000,99.825000,99.815000,99.780000,99.805000,99.790000,99.765000,99.710000,99.700000,99.620000,99.465000,99.385000,99.305000,99.210000,99.120000,99.030000,98.945000,98.865000,98.785000,98.695000,-0.500000,0.500000,1.000000,4.500000,5.000000,4.000000,2.000000,2.500000,1.500000,-2.500000,4.000000,3.000000,-0.500000,2.000000,5.500000,1.500000,4.000000,2.500000,7.500000,10.000000,8.500000,6.000000,11.000000,9.500000,7.000000,1.500000,17.000000,15.000000,9.000000,8.000000,30.500000,25.000000,24.000000,16.000000,32.500000,31.500000,23.500000,8.000000,40.000000,32.000000,16.500000,8.500000,41.500000,26.000000,18.000000,9.500000,35.000000,27.000000,19.000000,9.500000,36.000000,28.000000,18.500000,9.500000,36.000000,26.500000,17.500000,8.500000,34.500000,25.500000,16.500000,8.500000,34.000000,25.000000,16.500000,8.500000,33.500000,25.500000,17.500000,9.000000,-1.000000,-0.500000,-9.000000,-2.500000,5.500000,-13.000000,6.500000,-2.500000,-25.000000,-4.000000,-8.500000,-24.500000,-0.500000,-2.500000,-28.500000,-3.500000,-0.500000,-23.500000,5.000000,-16.500000,-3.500000,-6.500000,-14.000000,-3.500000,-7.500000,8.000000,4.500000,8.500000,6.000000,7.000000,-0.500000,-2.000000,1.500000,-0.500000,0.000000,3.000000,0.500000,1.500000,0.500000,2.000000,1.000000,1.000000,0.000000,0.000000,0.000000,0.000000,0.000000,0.000000,0.000000,1.500000,2.750000,0.000000,0.500000,1.250000,1.500000
  };

  std::vector<uint32_t> askSizes = {
33181,23847,8508,31532,12563,106191,3624,81157,11848,9735,33824,190,13681,2225,11334,11185,31,206,3455,184,433,502,2959,17607,68023,119865,18742,25454,57872,1138,1012,1108,7874,50628,6654,1927,766,71704,6051,13204,35958,30707,1859,34348,3829,70008,200,1676,50,4866,645,9683,24762,60325,3164,7649,12072,35662,8198,5448,40507,31979,3187,13864,3895,4606,9744,1651,31225,29452,908,18350,23153,31317,4637,4139,9754,38807,1536,2934,6756,13504,7684,6382,2617,6288,469,690,1156,2053,4900,1793,125,6514,61,40,2788,1066,86,574,1390,567,404,1673,100,1284,1441,432,1928,184,1235,522,246,246,53,2024,1048,2941,2578,246,3356,1348,805,7572,829,192,1916,334,7843,120,246,120,15,875,153,1052,0,955,101,86,170,272,93,17,19
  };

  std::vector<double> valuesWExpected = {
0.744872472307,0.683139809994,0.662193325246,0.814189781317,0.621779703753,0.747194753728,0.256398127918,0.648417303903,0.308350449975,0.252774603154,0.417546404606,0.173954016912,0.269805485489,0.117877054595,0.244028686838,0.237371017608,0.072698005475,0.075498344353,0.135904378149,0.106841003365,0.338393262344,0.355007042184,0.817294316633,0.309798321493,0.590842618639,0.945801247620,0.332475563012,0.360513522631,0.560294565385,0.528460026871,0.139803433434,0.131091571049,0.273660373456,0.541557937805,0.232109887769,0.242610799430,0.292933439539,0.860366201103,0.200524312740,0.301305492814,0.443700349335,0.692231897560,0.226925097775,0.419153909680,0.337231374578,0.604077809558,0.309749899112,0.151410039297,0.452647765928,0.619229359769,0.147986485869,0.224153964944,0.355366008504,0.558336815910,0.159263931887,0.216205920363,0.326940361534,0.435293004768,0.211163443806,0.185822495947,0.415728276642,0.591024534178,0.130249760077,0.225000000000,0.309241006336,0.552933088176,0.223136729384,0.256476119746,0.396881594433,0.419022672418,0.230228147714,0.304351770161,0.349428104193,0.406128058622,0.180706945080,0.217324641953,0.232808934536,0.467509358195,0.160950302889,0.189591666484,0.250579328756,0.283513668101,0.200711235361,0.175798179740,0.253071136244,0.205195029180,0.093541434669,0.078134499422,0.078660663613,0.134703377834,0.144620192228,0.102371871137,0.101044544633,0.218471966165,0.130652210085,0.031937438845,0.161786896874,0.082553013270,0.032326459750,0.077685262438,0.100112436790,0.043098723879,0.261275716438,0.131595972583,0.030166206258,0.154499190936,0.087364180303,0.037249161064,0.144654761415,0.046850827100,0.078086490509,0.078930349043,0.071833139984,0.063874877691,0.067044761167,0.088402488653,0.073484692283,0.108995412748,0.104163333280,0.040620192023,0.139481181526,0.086486993242,0.068117545464,0.204352636391,0.073314391493,0.042071367936,0.152249794745,0.065498091575,0.199524434594,0.078771822373,0.231451938856,0.040311288741,0.133529023062,0.066876752313,0.116490342947,0.089693923986,0.000000000000,0.084202137740,0.031144823005,0.028195744360,0.026832815730,0.050398412673,0.027748873851,0.008660254038,0.010723805295
  };

  auto invv = CurveWorker::INVALID_VALUE;
  std::vector<double> valuesMExpected = {
99.818504915876,99.823722518642,99.814514937286,99.778810840166,99.804187618013,99.785244895218,99.763621843626,99.705174339093,99.696884728650,99.616191016511,99.460149846569,99.384843027098,99.300301531699,99.205996761425,99.115241813602,99.025037270388,98.944853358562,98.864096491228,98.780323497564,98.694597021463,-0.509453322854,0.490042053479,0.988925400841,4.041364938786,4.512861828442,3.665009390301,1.576126289126,2.010387012387,1.039132927723,-2.510187273964,3.870555129189,2.838812918243,-0.762852183202,1.568440254360,5.191229698376,1.418153244988,3.977683253700,2.257832025181,7.123787615021,9.636393677370,8.043378879464,5.839795694773,10.909748519274,9.011241391087,6.915827654430,1.020374886958,16.994788681015,14.817230098146,8.999389916541,7.968274459179,30.426369863014,24.518210767241,23.509799263570,15.516223455444,32.188152966686,31.090918814847,23.217653662644,7.529475406375,39.540367795470,31.605560382276,15.914062952034,8.271127365377,41.030356616564,25.315358024691,17.898175258810,9.462336664105,34.510745129544,26.937252964427,18.504412278196,9.080646998519,35.957173851523,27.504750080967,18.025941850942,9.025327391779,35.645000765580,26.280912555579,17.050092250923,8.056116029556,34.351766068327,25.295938238976,16.231008122312,8.079995023638,33.523147573539,24.483740495066,16.397845265048,8.126647666548,33.366000000000,25.217444717445,17.032929292929,8.717139707909,-1.585704040163,-0.927719465649,-9.030607247796,-2.841190027237,5.491066198008,-13.098039215686,6.233715377268,-2.891049156273,-25.205741626794,-4.237779618890,-8.846719880269,-25.263122476447,-0.514795283088,-2.741518694962,-28.774725274725,-3.634478424801,-0.971994759253,-24.278378378378,4.769653524492,-16.709567198178,-4.006355063551,-6.709470304976,-14.119186046512,-3.650735294118,-7.529477196885,7.352527191299,4.014814814815,7.881102693603,5.405990783410,6.627272727273,-0.931251606271,-2.450534759358,1.066271551724,-0.953304597701,-0.385581395349,2.728813559322,0.293356341674,1.305361305361,0.007472996734,1.951651893634,0.988519693859,0.815384615385,-0.002103196859,-0.489100055897,-0.028187177598,-0.326911124922,invv,-0.168370944994,-0.130154639176,1.364779874214,2.454861111111,-0.133858267716,0.349025974026,0.966666666666,1.293478260870
  };

  std::vector<double> valuesYExpected = {
99.817699821132,99.822905591523,99.813505636223,99.776994911338,99.801929910614,99.784845638495,99.762585427946,99.705154355695,99.695784278303,99.616903759287,99.462059705724,99.387063952654,99.304143059376,99.210852146362,99.120641136810,99.031131151324,98.951363890552,98.870576734991,98.788745270688,98.703226420982,-0.520577039090,0.419418490938,0.939995530028,4.070490979453,4.591068018543,3.651072488515,1.576991051805,2.097568090895,1.157572560867,-2.493499927648,3.805995302875,2.865999772847,-0.785072715667,1.708427211980,5.092020827699,1.440948339184,3.934448266832,2.226021054852,7.184055564273,9.677555491920,7.969128279940,5.743107225088,10.614563231096,8.906136019115,6.680114964264,0.937007739175,16.794187920809,14.568166865958,8.825059640869,7.888051901694,30.052572222199,24.309464997111,23.372457257935,15.484405356241,31.809040304131,30.872032564956,22.983980663262,7.499575307021,39.164121892702,31.276069991008,15.791664634767,8.292089327746,40.605161292421,25.120755936180,17.621180629159,9.329091301413,34.141856891451,26.642281584430,18.350192256684,9.021100955271,35.593280133006,27.301190805259,17.972099503846,8.950998548575,35.277916882414,25.948825581001,16.927724625730,7.976726077155,34.027541137160,25.006440181889,16.055441633314,8.078715556159,33.189586612153,24.238588063578,16.261861986423,8.183146430264,32.790473034225,24.813746957070,16.735031400911,8.551884970647,-1.460572569118,-0.738154069929,-9.037572179290,-2.711076958487,5.376140734210,-12.988192617934,6.144572416163,-2.776875705965,-24.960551394500,-4.201927139628,-8.754200995608,-24.624984739859,-0.517593842871,-2.745666697432,-28.549558661607,-3.517086170237,-0.855931360929,-23.810973371612,4.806099485913,-16.692342293672,-4.089284669252,-6.951044162519,-14.158921022393,-3.784239828874,-7.596353454547,7.580792623168,3.886205010288,7.984830049221,5.362800034103,6.577620155261,-0.792514020726,-2.558527621917,0.952270279298,-1.037001973667,-0.350918874687,2.802807098781,0.307990346142,1.422467630954,0.070102406696,1.916657870533,0.974272471420,0.665862639307,-0.101989479004,-0.679589767598,-0.104430874105,-0.368738540383,3.152649005419,9.737883318758,-2.204707600801,-18.705812653197,-28.152192069687,6.445266162089,3.561941574458,-2.004996982454,-7.234435999903
  };
  // clang-format off

  XMLConfig xmlConfig(XML);
  Controller controller("test-run", StartupMode::FORCE_NEW, xmlConfig);
  Engine& e = controller;
  CGEngine cgEngine(e, false);

  auto curveWorkerPtr = std::make_shared<CurveWorker>(cgEngine);
  XMLConfig xmlCurveWorkerConfig(XML_WORKER);
  curveWorkerPtr->initialize(*xmlCurveWorkerConfig.document.RootElement());

  auto bboPubHandle = e.registerSignal<BBOSignal>(nullptr, "BBO");
  auto tstatusPubHandle = e.registerSignal<TStatusSignal>(nullptr, "TStatus");
  auto& sigAllocator = e.getSigAllocator();

  auto curveValueSigName = muse2::SigName("STIRCurveValue");
  auto curveLiquidityMidSigName = muse2::SigName("STIRLiquidityMid");
  auto curveTestNodeSigName = muse2::SigName("CurveTestNode");

  g_globalMuse2RatesCurveValues.resize(bidPrices.size());
  g_globalMuse2RatesLiqMidValues.resize(bidPrices.size());

  for (auto i = muse2::SymbolVenueIndex{0}; i < static_cast<muse2::SymbolVenueIndex>(bidPrices.size()); ++i)
  {
    using muse2_rates::cgnode::short_term_interest_rate_curve::CurveValue;
    using muse2_rates::cgnode::short_term_interest_rate_curve::CurveLiquidityMid;
    using muse2::cg::NonThrottler;

    cgEngine.addNode(std::make_unique<CurveValue<NonThrottler>>(cgEngine, curveValueSigName, i, curveWorkerPtr));
    cgEngine.addNode(std::make_unique<CurveLiquidityMid<NonThrottler>>(cgEngine, curveLiquidityMidSigName, i, curveWorkerPtr));

    auto& value1 = gsl::at(g_globalMuse2RatesCurveValues, i);
    auto& value2 = gsl::at(g_globalMuse2RatesLiqMidValues, i);
    cgEngine.addNode(std::make_unique<CurveTestNode<NonThrottler>>(cgEngine, curveTestNodeSigName, i, value1, value2));
  }

  cgEngine.initializeGraph();
  controller.start();
  curveWorkerPtr->start();

  // Publish TradingStatus for the scenario
  for (auto i = uint32_t{0}; i < static_cast<uint32_t>(bidPrices.size()); ++i)
  {
    auto tstatusSigPtr = sigAllocator.makeShared<TStatusSignal>(Clock::nonBulletNow());
    tstatusSigPtr->tstatus.exchTime = Clock::nonBulletNow();
    tstatusSigPtr->tstatus.instrState.coarseState = muse2::TCoarseState::OPEN;
    tstatusSigPtr->tstatus.instrState.fineState = muse2::TFineState::OPEN_REGULAR;
    tstatusPubHandle.publish(SymbolVenueIndex{i}, tstatusSigPtr);
  }

  // Publish BBOs for the scenario
  for (auto i = uint32_t{0}; i < static_cast<uint32_t>(bidPrices.size()); ++i)
  {
    auto bboSigPtr = sigAllocator.makeShared<BBOSignal>(Clock::nonBulletNow());
    bboSigPtr->exchTime = Clock::nonBulletNow();
    bboSigPtr->bid.price = bidPrices[i];
    bboSigPtr->bid.size = bidSizes[i];
    bboSigPtr->bid.orderCount = 1;
    bboSigPtr->ask.price = askPrices[i];
    bboSigPtr->ask.size = askSizes[i];
    bboSigPtr->ask.orderCount = 1;
    bboPubHandle.publish(SymbolVenueIndex{i}, bboSigPtr);
  }

  for (auto j = uint32_t{0}; j < static_cast<uint32_t>(valuesWExpected.size()); ++j)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
    REQUIRE(std::abs(valuesWExpected[j] - curveWorkerPtr->getCurveWeight(SymbolVenueIndex{j})) < 1e-11);
  }

  for (auto k = uint32_t{0}; k < static_cast<uint32_t>(valuesMExpected.size()); ++k)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
    REQUIRE(std::abs(valuesMExpected[k] - curveWorkerPtr->getCurveLiquidityMid(SymbolVenueIndex{k})) < 1e-11);
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
    REQUIRE(std::abs(valuesMExpected[k] - g_globalMuse2RatesLiqMidValues[k]) < 1e-11);
  }

  for (auto l = uint32_t{0}; l < static_cast<uint32_t>(valuesYExpected.size()); ++l)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
    REQUIRE(std::abs(valuesYExpected[l] - curveWorkerPtr->getLastCurveValue(SymbolVenueIndex{l})) < 1e-11);
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-vararg)
    REQUIRE(std::abs(valuesYExpected[l] - g_globalMuse2RatesCurveValues[l]) < 1e-11);
  }
}
