#pragma once

#include "i2c_device.hpp"
#include "rpesp/config/settings.hpp"

namespace board {
struct Power {
    double volts, amps, watts;
};

inline esp_err_t read_power(Power &result, unsigned shunt_microohms = cfg::shunt_microohms) {
    if (!cfg::ina226)
        return ESP_ERR_NOT_SUPPORTED;
    if (!shunt_microohms)
        return ESP_ERR_INVALID_ARG;
    uint8_t raw[2]{};
    constexpr rpesp::I2cDevice monitor(rpesp::I2cBus::local, 0x40);
    auto value = [&]() { return (raw[0] << 8) | raw[1]; };
    auto e = monitor.read_register(1, raw);
    if (e != ESP_OK)
        return e;
    double amps = int16_t(value()) * 2.5 / shunt_microohms;
    e = monitor.read_register(2, raw);
    if (e != ESP_OK)
        return e;
    double volts = value() * 0.00125;
    result = {volts, amps, volts * amps};
    return ESP_OK;
}
} // namespace board
