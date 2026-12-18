#pragma once

#include "FreeRTOS.h"
#include <cassert>

inline void vTaskDelay(unsigned) {}

inline TaskHandle_t scheduled{};
inline bool notified{};
inline void (*on_wait)(){};

inline int xTaskCreate(TaskHandle_t fn, const char *, unsigned, void *, unsigned, TaskHandle_t *out) {
    scheduled = *out = fn;
    return pdPASS;
}

inline void xTaskNotifyGive(TaskHandle_t task) {
    assert(task == scheduled);
    notified = true;
}

inline unsigned ulTaskNotifyTake(int, unsigned delay) {
    if (on_wait)
        on_wait();
    assert(delay && notified);
    notified = false;
    return 1;
}

inline void vTaskDelete(void *) { scheduled = nullptr; }
