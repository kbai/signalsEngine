cmake_minimum_required(VERSION 3.5 FATAL_ERROR)

project(recipe-07 LANGUAGES CXX)

# Debug flags are controlled by CMake build type / config.
# For Unix Makefiles (single-config), default to Debug if not specified.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
	set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "RelWithDebInfo" "MinSizeRel")
endif()

option(MUSE2_ENABLE_DEBUG_FLAGS "Add extra debug-friendly compiler flags in Debug builds" ON)

if(MUSE2_ENABLE_DEBUG_FLAGS)
	add_compile_options(
		$<$<CONFIG:Debug>:-g>
		$<$<CONFIG:Debug>:-O0>
		$<$<CONFIG:Debug>:-fno-omit-frame-pointer>
	)
endif()

option(MUSE2_BUILD_TESTS "Build unit tests" ON)

if(MUSE2_BUILD_TESTS)
	enable_testing()
endif()

# -------------------------------------------------------------------------------------------------
# KDB+ client artifacts (k.h + c.o)
#
# This repo does not vendor these artifacts, but the upstream KxSystems/kdb repo provides them.
# CMake will find them locally or download them into the build directory.
# -------------------------------------------------------------------------------------------------
set(MUSE2_KDB_INCLUDE_DIR "" CACHE PATH "Directory containing k.h (KDB+ C client header)")
option(MUSE2_KDB_FETCH_HEADER "If k.h is missing, download it from KxSystems/kdb into the build directory" ON)
option(MUSE2_KDB_FETCH_C_OBJECT "If c.o is missing, download it from KxSystems/kdb into the build directory (Linux x86_64 only)" ON)

set(MUSE2_KDB_KH_URL "https://raw.githubusercontent.com/KxSystems/kdb/master/c/c/k.h" CACHE STRING
	"URL to download k.h from (default: KxSystems/kdb)")
set(MUSE2_KDB_C_O_URL "https://raw.githubusercontent.com/KxSystems/kdb/844514c58ba7c3e1d37995e48bf595d8da4cae5b/l64/c.o" CACHE STRING
	"URL to download c.o from (default: KxSystems/kdb linux64 c.o)")

# ---- k.h ----
find_path(MUSE2_KDB_INCLUDE_DIR
	NAMES k.h
	HINTS "${MUSE2_KDB_INCLUDE_DIR}"
	PATHS
	"${CMAKE_SOURCE_DIR}/third_party/kx/include"
	"/usr/local/include"
	"/usr/include"
)

if((NOT MUSE2_KDB_INCLUDE_DIR) AND MUSE2_KDB_FETCH_HEADER)
	set(_muse2_kdb_fetch_dir "${CMAKE_BINARY_DIR}/_deps/kxsystems_kdb/include")
	file(MAKE_DIRECTORY "${_muse2_kdb_fetch_dir}")
	set(_muse2_kh_dst "${_muse2_kdb_fetch_dir}/k.h")
	message(STATUS "k.h not found locally; downloading from ${MUSE2_KDB_KH_URL}")
	file(DOWNLOAD "${MUSE2_KDB_KH_URL}" "${_muse2_kh_dst}"
		TLS_VERIFY ON
		STATUS _muse2_kh_dl_status
	)
	list(GET _muse2_kh_dl_status 0 _muse2_kh_dl_code)
	list(GET _muse2_kh_dl_status 1 _muse2_kh_dl_msg)

	if(_muse2_kh_dl_code EQUAL 0)
		set(MUSE2_KDB_INCLUDE_DIR "${_muse2_kdb_fetch_dir}")
	else()
		message(FATAL_ERROR "Failed to download k.h (${_muse2_kh_dl_code}): ${_muse2_kh_dl_msg}")
	endif()
endif()

if(NOT MUSE2_KDB_INCLUDE_DIR)
	message(FATAL_ERROR "k.h was not found. Set -DMUSE2_KDB_INCLUDE_DIR=/path/to/include or enable -DMUSE2_KDB_FETCH_HEADER=ON")
endif()

# ---- c.o ----
if(NOT DEFINED MUSE2_KDB_C_OBJECT)
	set(MUSE2_KDB_C_OBJECT "" CACHE FILEPATH "Path to KDB+ client object file (c.o); may be relative to project root")
endif()

set(_muse2_kdb_c_object_abs "")

if(MUSE2_KDB_C_OBJECT)
	if(IS_ABSOLUTE "${MUSE2_KDB_C_OBJECT}")
		set(_muse2_kdb_c_object_abs "${MUSE2_KDB_C_OBJECT}")
	else()
		set(_muse2_kdb_c_object_abs "${CMAKE_SOURCE_DIR}/${MUSE2_KDB_C_OBJECT}")
	endif()
endif()

if((NOT _muse2_kdb_c_object_abs) AND EXISTS "/usr/local/lib/c.o")
	set(_muse2_kdb_c_object_abs "/usr/local/lib/c.o")
endif()

if((NOT _muse2_kdb_c_object_abs) AND MUSE2_KDB_FETCH_C_OBJECT)
	if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND(CMAKE_SYSTEM_PROCESSOR MATCHES "(x86_64|amd64)"))
		set(_muse2_kdb_fetch_lib_dir "${CMAKE_BINARY_DIR}/_deps/kxsystems_kdb/lib")
		file(MAKE_DIRECTORY "${_muse2_kdb_fetch_lib_dir}")
		set(_muse2_c_o_dst "${_muse2_kdb_fetch_lib_dir}/c.o")
		message(STATUS "c.o not found locally; downloading from ${MUSE2_KDB_C_O_URL}")
		file(DOWNLOAD "${MUSE2_KDB_C_O_URL}" "${_muse2_c_o_dst}"
			TLS_VERIFY ON
			STATUS _muse2_co_dl_status
		)
		list(GET _muse2_co_dl_status 0 _muse2_co_dl_code)
		list(GET _muse2_co_dl_status 1 _muse2_co_dl_msg)

		if(_muse2_co_dl_code EQUAL 0)
			set(_muse2_kdb_c_object_abs "${_muse2_c_o_dst}")
		else()
			message(FATAL_ERROR "Failed to download c.o (${_muse2_co_dl_code}): ${_muse2_co_dl_msg}")
		endif()
	else()
		message(FATAL_ERROR "c.o is required but auto-download is not supported on ${CMAKE_SYSTEM_NAME}/${CMAKE_SYSTEM_PROCESSOR}. Set -DMUSE2_KDB_C_OBJECT=/path/to/c.o")
	endif()
endif()

if(NOT _muse2_kdb_c_object_abs)
	message(FATAL_ERROR "c.o was not found. Set -DMUSE2_KDB_C_OBJECT=/path/to/c.o or enable -DMUSE2_KDB_FETCH_C_OBJECT=ON")
endif()

set(MUSE2_KDB_C_OBJECT_ABS "${_muse2_kdb_c_object_abs}" CACHE FILEPATH "Resolved absolute path to KDB+ client object file (c.o)" FORCE)
message(STATUS "KDB+ artifacts: k.h: ${MUSE2_KDB_INCLUDE_DIR}; c.o: ${MUSE2_KDB_C_OBJECT_ABS}")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MODULE_PATH "/usr/local/lib")
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -std=c++20")
cmake_policy(SET CMP0079 NEW)

set_property(GLOBAL PROPERTY GLOBAL_DEPENDS_DEBUG_MODE 1)

# include(GNUInstallDirs)
# set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY
# ${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR})
# set(CMAKE_LIBRARY_OUTPUT_DIRECTORY
# ${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_LIBDIR})
# set(CMAKE_RUNTIME_OUTPUT_DIRECTORY
# ${CMAKE_BINARY_DIR}/${CMAKE_INSTALL_BINDIR})

# defines targets and sources
add_subdirectory(src/Muse2)

include_directories(${CMAKE_SOURCE_DIR}/src/)

message(STATUS "foo include dir: ${CMAKE_SOURCE_DIR}")
message(STATUS "cmake dir: ${LOG4CXX_LIBRARIES}")
