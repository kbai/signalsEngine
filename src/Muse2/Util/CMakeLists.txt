list(APPEND SOURCES
    BinRingBuffer.cpp
    ShmemRingBuffer.cpp
    Misc.cpp
    String.cpp
    Sys.cpp
    Net.cpp
)

add_library(util STATIC ${SOURCES})