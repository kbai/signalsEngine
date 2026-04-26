add_library(publishers OBJECT
   Timer.cpp
   Dummy.cpp
)

include_directories(${CMAKE_SOURCE_DIR}/src/)

target_compile_definitions(publishers PRIVATE MUSE2_AUTOREGISTER)
target_link_directories(publishers PUBLIC muse2eng)
target_link_directories(publishers PUBLIC muse2)

# muse2eng
# muse2)
