list(APPEND SIGS
    CSVTableLoader.cpp
)
include_directories(${CMAKE_SOURCE_DIR}/src)
add_library(table OBJECT ${SIGS})
target_compile_definitions(table PUBLIC MUSE2_AUTOREGISTER)
target_link_libraries(table PUBLIC muse2)