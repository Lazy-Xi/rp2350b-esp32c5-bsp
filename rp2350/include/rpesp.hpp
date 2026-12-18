#pragma once

#include "board.hpp"
#include "can.hpp"

namespace rpesp {
using board::init;
using board::init_peripherals;
using board::next_event;
using board::pending_events;
using board::peripherals_ready;
using board::poll;
using board::send_event;
} // namespace rpesp
