# These targets use separate Ninja trees so neither cross compiler leaks into the host build.
set(_pico_sdk "$ENV{PICO_SDK_PATH}")
if(WIN32 AND NOT _pico_sdk AND EXISTS "$ENV{SCOOP}/apps/pico-sdk/current/external/pico_sdk_import.cmake")
    file(TO_CMAKE_PATH "$ENV{SCOOP}/apps/pico-sdk/current" _pico_sdk)
endif()
set(PICO_SDK_PATH "${_pico_sdk}" CACHE PATH "Pico SDK root")
set(_eim "")
if(WIN32 AND NOT DEFINED ENV{IDF_PYTHON_ENV_PATH} AND EXISTS "$ENV{IDF_TOOLS_PATH}/eim_idf.json")
    file(TO_CMAKE_PATH "$ENV{IDF_TOOLS_PATH}/eim_idf.json" _eim)
endif()
set(RPESP_EIM_CONFIG "${_eim}" CACHE FILEPATH "Windows EIM JSON, empty for an activated ESP-IDF shell")
set(RPESP_RP_BUILD_TYPE Release CACHE STRING "Pico SDK build type")
set_property(CACHE RPESP_RP_BUILD_TYPE PROPERTY STRINGS Release Debug RelWithDebInfo MinSizeRel)
set(RPESP_JOBS 8 CACHE STRING "Parallel jobs per firmware build")
if(NOT RPESP_JOBS MATCHES "^[1-9][0-9]*$")
    message(FATAL_ERROR "RPESP_JOBS must be a positive integer")
endif()

# Resolve once at the BSP root before entering either SDK's source directory.
foreach(path IN ITEMS RPESP_CONFIG_FILE RPESP_EIM_CONFIG PICO_SDK_PATH)
    if(${path})
        get_filename_component(${path} "${${path}}" ABSOLUTE BASE_DIR "${CMAKE_SOURCE_DIR}")
    endif()
endforeach()
set(RPESP_EXAMPLE_LANGUAGE cpp CACHE STRING "Firmware example language")
set_property(CACHE RPESP_EXAMPLE_LANGUAGE PROPERTY STRINGS cpp c rust)
if(NOT RPESP_EXAMPLE_LANGUAGE MATCHES "^(cpp|c|rust)$")
    message(FATAL_ERROR "RPESP_EXAMPLE_LANGUAGE must be cpp, c or rust")
endif()
set(_common -G Ninja -D "RPESP_EXAMPLE_LANGUAGE:STRING=${RPESP_EXAMPLE_LANGUAGE}" -D "RPESP_PROFILE:STRING=${RPESP_PROFILE}"
    -D "RPESP_CONFIG_FILE:FILEPATH=${RPESP_CONFIG_FILE}" "-DCMAKE_EXPORT_COMPILE_COMMANDS=${CMAKE_EXPORT_COMPILE_COMMANDS}")
set(_rp_args "-DPICO_SDK_PATH:PATH=${PICO_SDK_PATH}" "-DCMAKE_BUILD_TYPE=${RPESP_RP_BUILD_TYPE}"
    "-DRPESP_BUILD_EXAMPLES:BOOL=${RPESP_BUILD_EXAMPLES}")
set(_rp_target "")
set(_esp_target "")
if(NOT RPESP_BUILD_EXAMPLES)
    set(_rp_target --target rp_esp_bsp)
    set(_esp_target --target librp_esp_bsp.a)
endif()

set(_rp_dir "${CMAKE_BINARY_DIR}/rp")
set(_esp_dir "${CMAKE_BINARY_DIR}/esp32c5")
add_custom_target(rp2350
    COMMAND "${CMAKE_COMMAND}" -S "${CMAKE_SOURCE_DIR}/examples/rp" -B "${_rp_dir}" ${_common} ${_rp_args}
    COMMAND "${CMAKE_COMMAND}" --build "${_rp_dir}" --parallel "${RPESP_JOBS}" ${_rp_target}
    USES_TERMINAL VERBATIM)

# When EIM is selected, activate it in a child process just for IDF.
if(RPESP_EIM_CONFIG)
    set(_esp_command powershell.exe -NoProfile -File "${CMAKE_CURRENT_LIST_DIR}/eim.ps1" "${RPESP_EIM_CONFIG}")
else()
    set(_esp_command "${CMAKE_COMMAND}")
endif()
add_custom_target(esp32c5
    COMMAND ${_esp_command} -S "${CMAKE_SOURCE_DIR}/examples/c5" -B "${_esp_dir}" ${_common} -DESP_PLATFORM=1
    COMMAND ${_esp_command} --build "${_esp_dir}" --parallel "${RPESP_JOBS}" ${_esp_target}
    USES_TERMINAL VERBATIM)
add_custom_target(firmware DEPENDS rp2350 esp32c5)
foreach(platform IN ITEMS rp2350 esp32c5)
    string(TOUPPER "${platform}" upper)
    if(RPESP_BUILD_${upper})
        add_custom_target(default_${platform} ALL DEPENDS ${platform})
    endif()
endforeach()
