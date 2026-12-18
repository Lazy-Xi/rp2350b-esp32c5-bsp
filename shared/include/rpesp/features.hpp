#pragma once

#include "rp_wire.hpp"
#include "rpesp/config/settings.hpp"
#include <span>

namespace rp_wire {
inline constexpr bool enabled(Op op, std::span<const Byte> args) {
    switch (op) {
    case Op::relay_set:
    case Op::relay_get:
        return cfg::relays;
    case Op::pwm_set:
    case Op::pwm_get:
        return cfg::pwm;
    case Op::i2c:
        return cfg::rp_i2c;
    case Op::spi_device:
        return cfg::spi_hub;
    case Op::spi:
        return !args.empty() && args[0] == 4 ? cfg::can : cfg::spi_hub;
    case Op::serial_tx:
    case Op::serial_rx:
        return cfg::rs485;
    case Op::pin:
        return cfg::gpio;
    case Op::irq:
        return cfg::can;
    case Op::capabilities:
    case Op::mail:
    case Op::events:
    case Op::info:
        return true;
    default:
        return false;
    }
}
} // namespace rp_wire
