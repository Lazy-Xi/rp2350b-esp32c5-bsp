#pragma once

namespace preset {
// Enable buses, outputs and GPIO here. The application must explicitly drive each output.
inline constexpr bool spi_hub = false, can = false, rs485 = false;
inline constexpr bool rp_i2c = true, esp_i2c = true, ina226 = true;
inline constexpr bool relays = false, pwm = false, gpio = true;
inline constexpr bool auto_init = true; // Initialize enabled peripherals at startup.
} // namespace preset
