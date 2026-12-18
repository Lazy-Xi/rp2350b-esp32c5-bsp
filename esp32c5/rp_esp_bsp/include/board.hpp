#pragma once

#include "esp_err.h"
#include <cstdint>

namespace board {
enum class ExpansionPin : unsigned { io8 = 8, io9 = 9, io23 = 23, io24 = 24 };

constexpr bool valid_pin(ExpansionPin pin) {
    return pin == ExpansionPin::io8 || pin == ExpansionPin::io9 || pin == ExpansionPin::io23 ||
           pin == ExpansionPin::io24;
}

esp_err_t configure_input(ExpansionPin pin);
esp_err_t configure_output(ExpansionPin pin, bool initial_high);
bool read(ExpansionPin pin);
esp_err_t write(ExpansionPin pin, bool high);

esp_err_t init_link();
bool peer_ready();

// One full-duplex byte per active-low CS. Call from one task.
esp_err_t exchange(std::uint8_t request, std::uint8_t &reply);
} // namespace board
