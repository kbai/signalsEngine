list(APPEND SIGS
    BookImbalanceSignal.cpp
    BookImbalanceDiffSignal.cpp
    TraderParamsSignal.cpp
    FloatSignal.cpp
    FloatVectorSignal.cpp
    IntSignal.cpp
    PositionSignal.cpp
    TimerSignal.cpp
    TradeSignal.cpp
    BBOSignal.cpp
    PriceBookUpdateSignal.cpp
    PriceBookCommitSignal.cpp
    ConsPriceBookCommitSignal.cpp
    AggTradeSignal.cpp
    OrderUpdateSignal.cpp
    ControlSignal.cpp
)
include_directories(${CMAKE_SOURCE_DIR}/src)
add_library(signals OBJECT ${SIGS})
target_compile_definitions(signals PUBLIC MUSE2_AUTOREGISTER)
target_link_libraries(signals PUBLIC muse2)

target_include_directories(signals SYSTEM PRIVATE "${MUSE2_KDB_INCLUDE_DIR}")