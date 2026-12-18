#pragma once

#include "board.hpp"
#include "pico/time.h"
#include "rpesp/can.hpp"

namespace board {
inline auto can_controller() {
    return rpesp::Mcp2515([](Bytes tx, Buffer rx) { return expansion_exchange(4, tx, rx); },
                          [](unsigned ms) { sleep_ms(ms); });
}
} // namespace board
