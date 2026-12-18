#ifndef RPESP_BSP_H
#define RPESP_BSP_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define RPESP_ABI_VERSION 1
#define RPESP_PAYLOAD_SIZE 20
#define RPESP_QUEUE_DEPTH 8
#define RPESP_TRANSFER_LIMIT 32

typedef int32_t rpesp_result;

enum {
    RPESP_OK = 0,
    RPESP_EMPTY = 1,
    RPESP_FULL = 2,
    RPESP_INVALID = -1,
    RPESP_UNSUPPORTED = -2,
    RPESP_TIMEOUT = -3,
    RPESP_INCOMPATIBLE = -4,
    RPESP_STATE = -5,
    RPESP_IO = -6,
    RPESP_NO_MEMORY = -7,
    RPESP_BAD_RESPONSE = -8
};

enum { RPESP_RP2350 = 1, RPESP_ESP32C5 = 2 };

enum {
    RPESP_CONNECTED,
    RPESP_DISCONNECTED,
    RPESP_INCOMPATIBLE_PEER,
    RPESP_READY,
    RPESP_CAN_IRQ,
    RPESP_RS485_RX,
    RPESP_FLAGS
};

enum { RPESP_GPIO_READ, RPESP_GPIO_INPUT, RPESP_GPIO_LOW, RPESP_GPIO_HIGH };

typedef struct {
    uint32_t value;
    uint16_t type;
    uint8_t size;
    uint8_t payload[RPESP_PAYLOAD_SIZE];
    uint8_t reserved;
} rpesp_message;

typedef struct {
    uint32_t value;
    rpesp_result error;
    uint32_t kind;
} rpesp_event;

typedef struct {
    uint32_t requests, faults, retries, recoveries, dropped_events, wake_errors;
    rpesp_result last_error;
    uint8_t connected, push_supported, reserved[2];
} rpesp_stats;

enum {
    RPESP_SPI_HUB = 1,
    RPESP_CAN = 2,
    RPESP_RS485 = 4,
    RPESP_RP_I2C = 8,
    RPESP_ESP_I2C = 16,
    RPESP_INA226 = 32,
    RPESP_RELAYS = 64,
    RPESP_PWM = 128,
    RPESP_GPIO = 256,
    RPESP_AUTO_INIT = 512,
    RPESP_LISTEN_ONLY = 1024,
    RPESP_REUSE_GPIO = 2048
};

typedef struct {
    uint32_t link_hz, spi_hz, baud, i2c_hz, shunt_microohms;
    uint16_t features, can_kbps;
    uint8_t schema, version, max_transfer, spi_slots, ready, parity, stop_bits;
    uint8_t hub_cs[4], can_cs, can_irq, rs485_dir, reserved[2];
} rpesp_capabilities;

typedef struct {
    uint32_t id;
    uint8_t extended, remote, length, data[8], reserved;
} rpesp_frame;

typedef struct {
    double volts, amps, watts;
} rpesp_power;

typedef struct {
    uint32_t flags;
    uint8_t ready, can_irq, rs485_rx, reserved;
} rpesp_levels;

rpesp_result rpesp_can_begin(uint16_t kbps, uint8_t listen_only);
rpesp_result rpesp_can_send(const rpesp_frame *frame);
rpesp_result rpesp_can_receive(rpesp_frame *frame);

/* ESP-only hardware monitoring and level snapshots. */
rpesp_result rpesp_read_status(rpesp_levels *levels);
rpesp_result rpesp_read_power(rpesp_power *power);
rpesp_result rpesp_local_i2c(uint8_t address, const uint8_t *tx, size_t ntx, uint8_t *rx, size_t nrx);

/* One owner per board. Initialize once, then poll regularly from task context.
   Pointer arguments are borrowed only until return. Initialize size before send. */
uint32_t rpesp_abi_version(void);
uint32_t rpesp_platform(void);
rpesp_result rpesp_init(void);
rpesp_result rpesp_init_peripherals(void);
rpesp_result rpesp_poll(void);
rpesp_result rpesp_send(const rpesp_message *message);
rpesp_result rpesp_receive(rpesp_message *message);
uint32_t rpesp_pending(void);
/* Local snapshot on RP, checked peer negotiation on ESP. */
rpesp_result rpesp_get_capabilities(rpesp_capabilities *caps);
rpesp_result rpesp_set_flags(uint32_t flags); /* RP only */

/* ESP-only link supervision. Stop is asynchronous. */
rpesp_result rpesp_recover(void);
rpesp_result rpesp_get_stats(rpesp_stats *stats);
rpesp_result rpesp_next_event(rpesp_event *event);
rpesp_result rpesp_start_events(uint32_t interval_ms, uint8_t push);
rpesp_result rpesp_stop_events(void);
rpesp_result rpesp_events_running(uint8_t *running);

/* RP peripherals, local on RP and remote on ESP. Non-overlapping buffers,
   1..32 bytes. Either I2C direction may be NULL with length zero. */
rpesp_result rpesp_gpio(uint8_t pin, uint8_t mode, uint8_t *sample);
rpesp_result rpesp_relay(uint8_t channel, uint8_t high);
rpesp_result rpesp_pwm(uint8_t channel, uint16_t duty);
rpesp_result rpesp_spi(uint8_t slot, uint8_t mode, uint16_t khz, const uint8_t *tx, uint8_t *rx,
                       size_t len);
rpesp_result rpesp_i2c(uint8_t address, const uint8_t *tx, size_t ntx, uint8_t *rx, size_t nrx);
rpesp_result rpesp_rs485_write(const uint8_t *data, size_t len);
rpesp_result rpesp_rs485_read(uint8_t *data, size_t len, size_t *count);

#ifdef __cplusplus
}
#endif
#endif
