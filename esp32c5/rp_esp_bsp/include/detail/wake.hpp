#pragma once

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace board::wake {
esp_err_t attach(TaskHandle_t task);
void detach();
void mask();
esp_err_t arm();
void pulse_cs();
} // namespace board::wake

namespace rp::detail {
esp_err_t enable_push(TaskHandle_t task);
void disable_push();
void notify_outbox();
} // namespace rp::detail
