add_library(bb
    b.cc
)
add_executable(aa
    aa.cc
)
target_link_libraries(aa
    bb)
