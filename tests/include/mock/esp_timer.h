#pragma once

inline long long mock_tick_us = 1;

inline long long esp_timer_get_time() {
    static long long t = 0;
    return t += mock_tick_us;
}
