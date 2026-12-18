if(NOT TARGET pico_stdlib)
    message(FATAL_ERROR "Initialize the Pico SDK with pico_sdk_init() before adding rp2350")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/../cmake/profile.cmake")
add_library(rp_esp_bsp STATIC src/board.cpp src/service.cpp ../shared/src/abi.cpp)
target_compile_definitions(rp_esp_bsp PRIVATE RPESP_ABI_RP=1)
add_library(rpesp::bsp ALIAS rp_esp_bsp)
target_include_directories(rp_esp_bsp PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(rp_esp_bsp PUBLIC
    pico_stdlib pico_rand hardware_spi hardware_uart hardware_i2c hardware_pwm)
rpesp_configure_target(rp_esp_bsp PUBLIC)
