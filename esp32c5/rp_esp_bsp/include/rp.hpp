#pragma once

#include "esp_err.h"
#include "rpesp/capabilities.hpp"
#include "rpesp/message.hpp"
#include "rpesp/spi.hpp"
#include <cstdint>
#include <span>

namespace rp {
struct Info {
    std::uint8_t version, relays, pwm, i2c_buses;
};

struct Output {
    bool configured;
    std::uint16_t level;
};

enum class EventKind { connected, disconnected, incompatible, ready, can_irq, rs485_rx, flags };

struct Event {
    EventKind kind{};
    uint32_t value{};
    esp_err_t error{};
};

struct EventStatus {
    bool ready{}, can_irq{}, rs485_rx{};
    uint32_t flags{};
};

// Current levels, independent of the event queue.
[[nodiscard]] esp_err_t read_status(EventStatus &status);

struct LinkStats {
    uint32_t requests{}, faults{}, retries{}, recoveries{}, dropped_events{};
    bool connected{}, push_supported{};
    uint32_t wake_errors{};
    esp_err_t last_error{};
};

[[nodiscard]] LinkStats link_stats();
[[nodiscard]] esp_err_t check_capabilities(const rpesp::Capabilities &caps);
[[nodiscard]] esp_err_t negotiate(rpesp::Capabilities &caps);
[[nodiscard]] esp_err_t recover();

[[nodiscard]] esp_err_t poll_events();
[[nodiscard]] bool next_event(Event &event);
[[nodiscard]] bool send_event(const rpesp::Message &message);
[[nodiscard]] bool next_event(rpesp::Message &message);
[[nodiscard]] unsigned pending_events();

// Optional FreeRTOS worker. Stop requests are asynchronous.
[[nodiscard]] esp_err_t start_events(unsigned interval_ms = 100);
// Same event worker, with READY interrupts for RP-originated messages.
[[nodiscard]] esp_err_t start_push(unsigned fallback_ms = 500);
void stop_events();
[[nodiscard]] bool events_running();

esp_err_t read_info(Info &info);
[[nodiscard]] esp_err_t check_info(const Info &info);
// Returns the received fields even on a protocol or channel-count mismatch.
[[nodiscard]] esp_err_t probe(Info &info);

esp_err_t read_relay(unsigned channel, Output &state);
esp_err_t write_relay(unsigned channel, bool high);
esp_err_t read_pwm(unsigned channel, Output &state);
esp_err_t write_pwm(unsigned channel, std::uint16_t duty);

// Empty tx = read, empty rx = write, both present = repeated-start write/read.
esp_err_t i2c(unsigned bus, unsigned address, std::span<const std::uint8_t> tx,
              std::span<std::uint8_t> rx);
} // namespace rp

namespace rp {
enum class PinMode : uint8_t { read, input, low, high };

esp_err_t gpio(unsigned pin, PinMode mode, bool &sample);

esp_err_t spi(unsigned slot, std::span<const uint8_t> tx, std::span<uint8_t> rx);
esp_err_t spi(unsigned slot, std::span<const uint8_t> tx, std::span<uint8_t> rx,
              rpesp::SpiSettings settings);

inline auto spi_device(unsigned slot, rpesp::SpiSettings settings = {}) {
    auto transfer = [=](std::span<const uint8_t> tx, std::span<uint8_t> rx) {
        return spi(slot, tx, rx, settings);
    };
    return rpesp::SpiDevice<decltype(transfer), esp_err_t(ESP_ERR_INVALID_ARG)>(transfer);
}

esp_err_t can_pending(bool &pending);

esp_err_t rs485_write(std::span<const uint8_t> bytes);
esp_err_t rs485_read(std::span<uint8_t> bytes, std::size_t &count);
} // namespace rp
