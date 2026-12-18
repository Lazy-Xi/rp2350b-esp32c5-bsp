find_package(Threads REQUIRED)
set(rp "${CMAKE_CURRENT_LIST_DIR}/../rp2350")
set(c5 "${CMAKE_CURRENT_LIST_DIR}/../esp32c5/rp_esp_bsp")

# Keep assertions enabled even when the parent requested Release.
function(rpesp_test_options target)
    target_compile_features(${target} PRIVATE cxx_std_23)
    target_include_directories(${target} PRIVATE include/mock ../shared/include)
    if(MSVC)
        target_compile_options(${target} PRIVATE /UNDEBUG /W4 /utf-8)
        if(RPESP_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target} PRIVATE -UNDEBUG -Wall -Wextra)
        if(RPESP_WARNINGS_AS_ERRORS)
            target_compile_options(${target} PRIVATE -Werror)
        endif()
    endif()
endfunction()

add_executable(wire src/wire.cpp)
add_executable(peripherals src/peripherals.cpp "${rp}/src/board.cpp" "${rp}/src/service.cpp" ../shared/src/abi.cpp)
target_include_directories(peripherals PRIVATE "${rp}/include")
target_compile_definitions(peripherals PRIVATE RPESP_BOARD=1 RPESP_ABI_RP=1
    "RPESP_CONFIG_FILE=\"${CMAKE_CURRENT_LIST_DIR}/include/no_i2c.hpp\"")

# The two SDKs both expose board.hpp. Compile the RP service in its own include scope.
add_library(rpesp_test_service OBJECT "${rp}/src/service.cpp")
target_include_directories(rpesp_test_service PRIVATE "${rp}/include")
target_link_libraries(rpesp_test_service PRIVATE rpesp::shared)
rpesp_test_options(rpesp_test_service)

add_executable(loop src/loop.cpp src/abi.c ../shared/src/abi.cpp "${c5}/src/rp.cpp" "${c5}/src/events.cpp")
target_compile_features(loop PRIVATE c_std_11)
target_include_directories(loop PRIVATE "${c5}/include" ..)
target_link_libraries(loop PRIVATE rpesp_test_service rpesp::shared Threads::Threads)
foreach(test IN ITEMS wire peripherals loop)
    rpesp_test_options(${test})
    add_test(NAME rpesp.${test} COMMAND ${test})
    set_tests_properties(rpesp.${test} PROPERTIES TIMEOUT 30)
endforeach()
add_custom_target(check
    COMMAND "${CMAKE_CTEST_COMMAND}" --output-on-failure -C "$<CONFIG>"
    DEPENDS wire peripherals loop
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    USES_TERMINAL VERBATIM)

option(RPESP_TEST_RUST "Run Rust through the C ABI and the simulated SPI link" OFF)
if(RPESP_TEST_RUST)
    find_program(RPESP_CARGO cargo REQUIRED)
    set(output "${CMAKE_BINARY_DIR}/cargo")
    find_program(RPESP_RUSTC rustc REQUIRED)
    execute_process(COMMAND "${RPESP_RUSTC}" --print file-names --crate-type staticlib
                    --crate-name rpesp_loop "${CMAKE_CURRENT_LIST_DIR}/src/abi.rs"
                    OUTPUT_VARIABLE filename OUTPUT_STRIP_TRAILING_WHITESPACE
                    COMMAND_ERROR_IS_FATAL ANY)
    set(archive "${output}/release/${filename}")
    add_custom_target(rust_loop
        COMMAND "${RPESP_CARGO}" build --locked --release -p rpesp-loop --target-dir "${output}"
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}" BYPRODUCTS "${archive}" VERBATIM)
    add_dependencies(loop rust_loop)
    target_compile_definitions(loop PRIVATE RPESP_TEST_RUST=1)
    target_link_libraries(loop PRIVATE "${archive}")
    add_test(NAME rpesp.rust COMMAND loop --rust)
    set_tests_properties(rpesp.rust PROPERTIES TIMEOUT 30)
endif()
