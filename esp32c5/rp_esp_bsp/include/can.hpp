#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "rp.hpp"
#include "rpesp/can.hpp"

namespace rp {
inline auto can_controller() {
    return rpesp::Mcp2515(
        [](std::span<const uint8_t> tx, std::span<uint8_t> rx) { return spi(4, tx, rx) == ESP_OK; },
        [](unsigned ms) { vTaskDelay(pdMS_TO_TICKS(ms) + 2); });
}
} // namespace rp
