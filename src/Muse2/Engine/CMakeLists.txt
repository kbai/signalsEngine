
add_executable(engine Main.cpp)

find_package(Threads REQUIRED)

target_link_libraries(engine
   PUBLIC
   nodes
   table
   signals
   controller
   Threads::Threads
   ${MUSE2_KDB_C_OBJECT_ABS}
)

if(MUSE2_BUILD_TESTS)
   add_executable(engine_bullet_mode_pbupdate_test EngineBulletModePbUpdate.test.cpp)
   target_link_libraries(engine_bullet_mode_pbupdate_test
      PUBLIC
      nodes
      table
      signals
      controller
      Threads::Threads
      ${MUSE2_KDB_C_OBJECT_ABS}
   )
   add_test(NAME engine_bullet_mode_pbupdate_test COMMAND engine_bullet_mode_pbupdate_test)

   add_executable(trader_btc_macd_fairvalue_test TraderBtcMacdFairValue.test.cpp)
   target_link_libraries(trader_btc_macd_fairvalue_test
      PUBLIC
      nodes
      table
      signals
      controller
      Threads::Threads
      ${MUSE2_KDB_C_OBJECT_ABS}
   )
   add_test(NAME trader_btc_macd_fairvalue_test COMMAND trader_btc_macd_fairvalue_test)

   add_executable(order_manager_missing_order_test OrderManagerMissingOrder.test.cpp)
   target_include_directories(order_manager_missing_order_test
      PRIVATE
      ${CMAKE_SOURCE_DIR}/src/Muse2/Node/Sources/binapi/include
   )
   target_link_libraries(order_manager_missing_order_test
      PUBLIC
      nodes
      table
      signals
      controller
      Threads::Threads
      ${MUSE2_KDB_C_OBJECT_ABS}
   )
   add_test(NAME order_manager_missing_order_test COMMAND order_manager_missing_order_test)
endif()

add_library(controller OBJECT
   Controller.cpp
   SigCacheNode.cpp)

target_link_libraries(controller
   PUBLIC
   muse2eng
   muse2
   signals
   util
   log4cxx
   tinyxml2
   numa
   date-tz
   curl
   boost_system
   boost_filesystem
   boost_thread
   boost_date_time
   boost_chrono
   boost_regex
   boost_serialization
   boost_program_options
)
link_libraries(
   curl
)

include_directories(${CMAKE_SOURCE_DIR}/src/)
message(STATUS "foo1 include dir: ${CMAKE_SOURCE_DIR}")
