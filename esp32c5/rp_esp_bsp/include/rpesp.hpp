#pragma once

#include "board.hpp"
#include "can.hpp"
#include "i2c_device.hpp"
#include "power.hpp"

namespace rpesp {
using rp::next_event;
using rp::pending_events;
using rp::send_event;

[[nodiscard]] inline esp_err_t poll() { return rp::poll_events(); }

// Call before starting application tasks. The peer may boot independently.
[[nodiscard]] inline esp_err_t init() {
    auto err = board::init_link();
    if (err != ESP_OK)
        return err;
    if constexpr (cfg::auto_init && cfg::esp_i2c)
        return board::init_i2c();
    return ESP_OK;
}
} // namespace rpesp
