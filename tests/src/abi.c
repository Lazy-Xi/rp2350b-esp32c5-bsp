#include "rpesp/bsp.h"
#include <assert.h>
#include <string.h>

void test_abi(void) {
    assert(rpesp_platform() == RPESP_ESP32C5 && rpesp_abi_version() == RPESP_ABI_VERSION);
    assert(sizeof(rpesp_message) == 28 && offsetof(rpesp_message, payload) == 7);
    rpesp_message m = {.type = 77, .value = 0x12345678, .size = 21};
    assert(rpesp_send(NULL) == RPESP_INVALID && rpesp_send(&m) == RPESP_INVALID);
    assert(rpesp_receive(NULL) == RPESP_INVALID && rpesp_receive(&m) == RPESP_EMPTY);
    assert(rpesp_get_capabilities(NULL) == RPESP_INVALID);
    assert(rpesp_set_flags(1) == RPESP_UNSUPPORTED);
    assert(rpesp_spi(0, 0, 0, NULL, m.payload, 1) == RPESP_INVALID);
    assert(rpesp_i2c(0x40, NULL, 1, NULL, 0) == RPESP_INVALID);
    assert(rpesp_start_events(0, 1) == RPESP_INVALID);
    assert(rpesp_recover() == RPESP_OK);
    rpesp_capabilities caps;
    assert(rpesp_get_capabilities(&caps) == RPESP_OK && caps.version == 2 && caps.max_transfer == 32);
    rpesp_frame invalid = {.length = 9};
    assert(rpesp_can_send(&invalid) == RPESP_INVALID);
    rpesp_levels levels;
    assert(rpesp_read_status(&levels) == RPESP_OK);
    rpesp_power power;
    if (caps.features & RPESP_INA226)
        assert(rpesp_read_power(&power) == RPESP_OK && power.volts == 1.0);
    rpesp_stats stats;
    assert(rpesp_get_stats(&stats) == RPESP_OK && stats.connected);
    m.size = 20;
    memset(m.payload, 0xa5, sizeof m.payload);
    assert(rpesp_send(&m) == RPESP_OK && rpesp_pending() == 1);
    assert(rpesp_poll() == RPESP_OK);
}

void test_reply(void) {
    rpesp_message m;
    assert(rpesp_poll() == RPESP_OK);
    assert(rpesp_receive(&m) == RPESP_OK && m.type == 78 && m.value == 0x12345678 && m.size == 20);
    for (size_t i = 0; i < m.size; ++i)
        assert(m.payload[i] == 0xa5);
    assert(rpesp_receive(&m) == RPESP_EMPTY);
    assert(rpesp_poll() == RPESP_OK && !rpesp_pending());
}
