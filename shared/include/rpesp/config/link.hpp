#pragma once

namespace preset {
// Enable buses, outputs and GPIO here. The application must explicitly drive each output.
inline constexpr bool spi_hub = false, can = false, rs485 = false;
inline constexpr bool rp_i2c = false, esp_i2c = false, ina226 = false;
inline constexpr bool relays = false, pwm = false, gpio = false;
inline constexpr bool auto_init = false; // Initialize enabled peripherals at startup.
} // namespace preset
