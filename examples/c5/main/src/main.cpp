#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "rpesp.hpp"

extern "C" void app_main() {
    ESP_ERROR_CHECK(rpesp::init());
    // READY wakes the worker. The longer timeout is a fallback, not the sample interval.
    ESP_ERROR_CHECK(rp::start_push(2000));
    for (;;) {
        rpesp::Message msg;
        while (rpesp::next_event(msg)) {
            if (msg.type == 3)
                ESP_LOGI("RPESP", "RP sample %lu", static_cast<unsigned long>(msg.value));
            if (msg.type == 2)
                ESP_LOGI("RPESP", "pong %lu", static_cast<unsigned long>(msg.value));
        }
        rp::Event status;
        while (rp::next_event(status)) {
            if (status.error != ESP_OK)
                ESP_LOGW("RPESP", "link: %s", esp_err_to_name(status.error));
        }
        vTaskDelay(pdMS_TO_TICKS(10) + 1);
    }
}
