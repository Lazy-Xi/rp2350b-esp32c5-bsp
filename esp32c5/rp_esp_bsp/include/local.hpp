#pragma once

#include "esp_err.h"
#include <cstdint>
#include <span>

namespace board {
esp_err_t init_i2c();
esp_err_t local_i2c(unsigned address, std::span<const uint8_t> tx, std::span<uint8_t> rx);
} // namespace board
