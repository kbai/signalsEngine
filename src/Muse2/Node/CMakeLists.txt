set(_node_sources
   Publisher/TextPublisher.cpp
   Publisher/KdbPublisher.cpp
   Timer.cpp
   Dummy.cpp
   KDBPBUpdate.cpp
   PriceBookUpdator.cpp
   BookImbalanceDiff.cpp
   OrderManager.cpp
   Sources/Investing.cpp
   Sources/ExchangeData.cpp
   Sources/UserData.cpp
   Sources/Trader.cpp
   Sources/TraderControl.cpp
   CGraph/EMACalculation.cpp
   CGraph/GARCHVolatilityCalculator.cpp
   CGraph/VolatilityCalculator.cpp
   CGraph/TimeVolatilityCalculator.cpp
   CGraph/TimeEMACalculator.cpp
   CGraph/TimeMACDCalculator.cpp
   CGraph/IsBuyerMakerReversalVolume.cpp
   CGraph/FloatEMACalculator.cpp
   CGraph/SumCalculator.cpp
   CGraph/PassiveBBOCalculator.cpp
   CGraph/BookImbalanceCalculator.cpp
)

add_library(nodes OBJECT ${_node_sources})

# add_subdirectory(Publisher)
add_subdirectory(Sources/binapi)
add_subdirectory(Sources)
include_directories(${CMAKE_SOURCE_DIR}/src/)
include_directories(${CMAKE_SOURCE_DIR}/src/Muse2/Node/Sources/binapi/include/)

target_include_directories(nodes SYSTEM PRIVATE "${MUSE2_KDB_INCLUDE_DIR}")

target_compile_definitions(nodes PRIVATE MUSE2_AUTOREGISTER)
target_link_directories(nodes PUBLIC muse2eng)
target_link_directories(nodes PUBLIC muse2)
target_link_libraries(nodes PUBLIC binapi)

# muse2eng
# muse2)
