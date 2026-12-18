#include "pico/time.h"
#include "rpesp.hpp"

int main() {
    rpesp::init();
    uint64_t due = time_us_64();
    uint32_t serial{};
    for (;;) {
        rpesp::poll();
        // Publish independently of any ESP request. Replace the counter with a sample.
        const uint64_t now = time_us_64();
        if (now >= due) {
            if (rpesp::send_event({.type = 3, .value = serial})) {
                ++serial;
                due = now + 1000000;
            } else {
                due = now + 10000;
            }
        }
        rpesp::Message msg;
        if (rpesp::pending_events() < rpesp::event_capacity && rpesp::next_event(msg)) {
            if (msg.type == 1) {
                msg.type = 2;
                (void)rpesp::send_event(msg);
            }
        }
        sleep_us(20);
    }
}
