#include "detail/wake.hpp"
#include "rp.hpp"
#include <mutex>

namespace rp {
namespace {
std::mutex worker_mutex;
TaskHandle_t worker{};
TickType_t period{};
bool stopping{}, push{}, failed{};

void event_task(void *) {
    TickType_t delay;
    bool active, irq;
    {
        std::lock_guard lock(worker_mutex);
        delay = period;
        active = !failed;
        irq = push;
    }
    while (active) {
        const auto err = poll_events();
        const TickType_t backoff = pdMS_TO_TICKS(500);
        ulTaskNotifyTake(pdTRUE, err != ESP_OK && delay < backoff ? backoff : delay);
        std::lock_guard lock(worker_mutex);
        active = !stopping;
    }
    if (irq)
        detail::disable_push();
    {
        std::lock_guard lock(worker_mutex);
        worker = nullptr;
        push = false;
    }
    vTaskDelete(nullptr);
}

esp_err_t start(unsigned interval_ms, bool irq) {
    if (!interval_ms || interval_ms > 60000)
        return ESP_ERR_INVALID_ARG;
    std::lock_guard lock(worker_mutex);
    if (worker)
        return ESP_ERR_INVALID_STATE;
    period = pdMS_TO_TICKS(interval_ms);
    if (!period)
        period = 1;
    stopping = failed = push = false;
    if (xTaskCreate(event_task, "rpesp_events", 4096, nullptr, 3, &worker) != pdPASS) {
        worker = nullptr;
        return ESP_ERR_NO_MEM;
    }
    if (irq) {
        const auto err = detail::enable_push(worker);
        failed = err != ESP_OK;
        push = !failed;
        return err;
    }
    return ESP_OK;
}
} // namespace

esp_err_t start_events(unsigned interval_ms) { return start(interval_ms, false); }

esp_err_t start_push(unsigned fallback_ms) { return start(fallback_ms, true); }

void detail::notify_outbox() {
    std::lock_guard lock(worker_mutex);
    if (worker && push && !stopping)
        xTaskNotifyGive(worker);
}

void stop_events() {
    std::lock_guard lock(worker_mutex);
    stopping = true;
    if (worker)
        xTaskNotifyGive(worker);
}

bool events_running() {
    std::lock_guard lock(worker_mutex);
    return worker != nullptr;
}
} // namespace rp
