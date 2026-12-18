#pragma once

#include "rpesp/message.hpp"
#include "rpesp/spi.hpp"
#include <cstdint>
#include <span>

namespace board {
using Bytes = std::span<const std::uint8_t>;
using Buffer = std::span<std::uint8_t>;

enum class I2c { bus0, bus1 };

// Initialize communications once, from one core. Relay and PWM pins stay inputs.
void init();
void init_peripherals();
bool peripherals_ready();

void poll();
[[nodiscard]] bool send_event(const rpesp::Message &message);
[[nodiscard]] bool next_event(rpesp::Message &message);
[[nodiscard]] unsigned pending_events();
// Publish a level bitmap from the same core as poll(). Reading it is non-destructive.
void set_event_flags(std::uint32_t flags);

bool rs485_pending();

bool gpio_input(unsigned pin);
bool gpio_output(unsigned pin, bool high);
bool gpio_read(unsigned pin, bool &high);

// SPI0 slave, one byte per CS assertion. IRQ high advertises a queued reply.
bool link_selected();
bool queue_reply(std::uint8_t value);
bool take_request(std::uint8_t &value);

bool expansion_irq();
bool expansion_exchange(unsigned slot, Bytes tx, Buffer rx);
bool expansion_exchange(unsigned slot, Bytes tx, Buffer rx, rpesp::SpiSettings settings);

inline auto spi_device(unsigned slot, rpesp::SpiSettings settings = {}) {
    auto transfer = [=](Bytes tx, Buffer rx) { return expansion_exchange(slot, tx, rx, settings); };
    return rpesp::SpiDevice<decltype(transfer), false>(transfer);
}

int i2c_write(I2c bus, std::uint8_t address, Bytes data);
int i2c_write_read(I2c bus, std::uint8_t address, Bytes prefix, Buffer data);
int i2c_read(I2c bus, std::uint8_t address, Buffer data);

void rs485_write(Bytes data);
std::size_t rs485_read(Buffer data);

// Physical pin level; the caller selects the polarity for its relay module.
bool relay_level(unsigned channel, bool high);
// 16-bit duty, counter clock = clk_sys / 1, fixed period of 65536 ticks.
bool pwm_level(unsigned channel, std::uint16_t duty);
} // namespace board
