cmake_minimum_required(VERSION 3.22)

# SDK projects own their toolchain, project() and cache. Never enable host tests
# or the firmware build driver when used via add_subdirectory/FetchContent.
if(NOT CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    include(cmake/targets.cmake)
    return()
endif()

project(rp2350b-esp32c5-bsp VERSION 1.0.0
    DESCRIPTION "RP2350B and ESP32-C5 board support package" LANGUAGES NONE)

set(RPESP_PROFILE board CACHE STRING "Base configuration shared by both processors")
set_property(CACHE RPESP_PROFILE PROPERTY STRINGS board link custom)
set(RPESP_CONFIG_FILE "" CACHE FILEPATH "Optional application configuration header")
option(BUILD_TESTING "Build host tests with CTest" ON)
option(RPESP_WARNINGS_AS_ERRORS "Treat host test warnings as errors" ON)
option(RPESP_BUILD_RP2350 "Include RP2350B in the default build" OFF)
option(RPESP_BUILD_ESP32C5 "Include ESP32-C5 in the default build" OFF)
option(RPESP_BUILD_EXAMPLES "Link the firmware examples in addition to the libraries" ON)

include(cmake/targets.cmake)
if(BUILD_TESTING)
    enable_language(C CXX)
    include(CTest)
    add_subdirectory(tests)
endif()
include(cmake/firmware.cmake)
include(cmake/install.cmake)
