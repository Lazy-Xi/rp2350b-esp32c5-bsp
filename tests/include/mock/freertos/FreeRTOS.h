#pragma once

using TickType_t = unsigned;
using TaskHandle_t = void (*)(void *);

constexpr unsigned pdMS_TO_TICKS(unsigned ms) { return ms; }

constexpr int pdPASS = 1, pdTRUE = 1;
