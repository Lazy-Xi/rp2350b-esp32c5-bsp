idf_component_register(
    SRCS "src/board.cpp" "src/rp.cpp" "src/local.cpp" "src/events.cpp" "../../shared/src/abi.cpp"
    INCLUDE_DIRS "include"
    PRIV_REQUIRES esp_driver_spi esp_driver_gpio esp_driver_i2c esp_timer esp_hw_support
    REQUIRED_IDF_TARGETS esp32c5
)
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/profile.cmake")
rpesp_configure_target(${COMPONENT_LIB} PUBLIC)
