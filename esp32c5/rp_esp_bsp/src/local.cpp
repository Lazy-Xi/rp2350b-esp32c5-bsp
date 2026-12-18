#include "local.hpp"
#include "driver/i2c_master.h"
#include "rpesp/config/settings.hpp"
#include <mutex>

namespace board {
namespace {
i2c_master_bus_handle_t bus{};
std::mutex guard;
} // namespace

esp_err_t init_i2c() {
    if (!cfg::esp_i2c)
        return ESP_ERR_NOT_SUPPORTED;
    std::lock_guard lock(guard);
    if (bus)
        return ESP_OK;
    i2c_master_bus_config_t cfg{};
    cfg.i2c_port = I2C_NUM_0;
    cfg.sda_io_num = GPIO_NUM_4;
    cfg.scl_io_num = GPIO_NUM_5;
    cfg.clk_source = I2C_CLK_SRC_DEFAULT;
    cfg.glitch_ignore_cnt = 7;
    return i2c_new_master_bus(&cfg, &bus);
}

esp_err_t local_i2c(unsigned address, std::span<const uint8_t> tx, std::span<uint8_t> rx) {
    if (!cfg::esp_i2c)
        return ESP_ERR_NOT_SUPPORTED;
    std::lock_guard lock(guard);
    if (!bus)
        return ESP_ERR_INVALID_STATE;
    if (address < 8 || address > 119 || (tx.empty() && rx.empty()))
        return ESP_ERR_INVALID_ARG;
    i2c_device_config_t cfg{};
    cfg.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    cfg.device_address = address;
    cfg.scl_speed_hz = ::cfg::i2c_hz;
    i2c_master_dev_handle_t dev{};
    auto e = i2c_master_bus_add_device(bus, &cfg, &dev);
    if (e != ESP_OK)
        return e;
    if (tx.empty())
        e = i2c_master_receive(dev, rx.data(), rx.size(), 50);
    else if (rx.empty())
        e = i2c_master_transmit(dev, tx.data(), tx.size(), 50);
    else
        e = i2c_master_transmit_receive(dev, tx.data(), tx.size(), rx.data(), rx.size(), 50);
    auto cleanup = i2c_master_bus_rm_device(dev);
    return e == ESP_OK ? cleanup : e;
}
} // namespace board
