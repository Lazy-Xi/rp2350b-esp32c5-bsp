#include "rpesp/bsp.h"
#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void rpesp_idle(void) { vTaskDelay(1); }
#else
#include "pico/time.h"

void rpesp_idle(void) { sleep_us(20); }
#endif

#ifdef RPESP_RUST_APP
extern int32_t rpesp_rust_main(void);

static int32_t run(void) { return rpesp_rust_main(); }
#else
static int32_t run(void) {
    int32_t err = rpesp_init();
    if (err)
        return err;
    const int client = rpesp_platform() == RPESP_ESP32C5;
    if (client) {
        if ((err = rpesp_start_events(500, 1)))
            return err;
        const rpesp_message ping = {.value = 42, .type = 1};
        if ((err = rpesp_send(&ping)))
            return err;
    }
    for (;;) {
        if (!client && (err = rpesp_poll()))
            return err;
        rpesp_message m;
        if (rpesp_pending() < RPESP_QUEUE_DEPTH && rpesp_receive(&m) == RPESP_OK) {
            if (!client && m.type == 1) {
                m.type = 2;
                if ((err = rpesp_send(&m)))
                    return err;
            }
        }
        rpesp_idle();
    }
}
#endif

#ifdef ESP_PLATFORM
void app_main(void) { (void)run(); }
#else
int main(void) { return (int)run(); }
#endif
