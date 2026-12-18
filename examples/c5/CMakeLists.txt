cmake_minimum_required(VERSION 3.22)
if(NOT EXISTS "$ENV{IDF_PATH}/tools/cmakev2/idf.cmake")
    message(FATAL_ERROR "Activate ESP-IDF 6.1 or set RPESP_EIM_CONFIG in the BSP root project")
endif()
set(IDF_TARGET esp32c5)
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../../esp32c5/rp_esp_bsp")
include("$ENV{IDF_PATH}/tools/cmakev2/idf.cmake")
project(rpesp_esp32c5 VERSION 1.0.0 LANGUAGES C CXX ASM)
idf_project_default()

if(CMAKE_EXPORT_COMPILE_COMMANDS AND PYTHON AND CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    add_custom_target(rpesp_clangd ALL
        COMMAND "${PYTHON}" "${CMAKE_CURRENT_LIST_DIR}/../../cmake/firmware_clangd.py" "${CMAKE_CXX_COMPILER}" esp
        WORKING_DIRECTORY "${CMAKE_BINARY_DIR}" VERBATIM)
    add_dependencies(_idf_rp_esp_bsp rpesp_clangd)
endif()
