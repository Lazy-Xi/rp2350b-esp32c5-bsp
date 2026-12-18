#include "board.hpp"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "hardware/pwm.h"
#include "hardware/spi.h"
#include "hardware/uart.h"
#include "rpesp/config/settings.hpp"
#include "rpesp/protocol.hpp"
#include <array>

namespace board {
namespace {
constexpr unsigned ready = 4, expansion_interrupt = cfg::active.can_irq,
                   direction = cfg::active.rs485_dir;
constexpr std::array<unsigned, 5> selects{cfg::active.hub_cs[0], cfg::active.hub_cs[1],
                                          cfg::active.hub_cs[2], cfg::active.hub_cs[3],
                                          cfg::active.can_cs};
constexpr std::array<unsigned, rpesp::pwm_channels> pwm_pins{28, 30, 32, 34};
constexpr unsigned bus_timeout_us = 50000;

void output(unsigned pin, bool high) {
    gpio_init(pin);
    gpio_put(pin, high);
    gpio_set_dir(pin, GPIO_OUT);
}

i2c_inst_t *controller(I2c bus) { return bus == I2c::bus0 ? i2c0 : i2c1; }
} // namespace

void init() {
    output(ready, false);
    spi_init(spi0, cfg::link_hz);
    spi_set_slave(spi0, true);
    gpio_pull_up(1);
    for (unsigned pin : {0u, 1u, 2u, 3u})
        gpio_set_function(pin, GPIO_FUNC_SPI);

    if constexpr (cfg::auto_init)
        init_peripherals();
}

static bool initialized = false;

bool peripherals_ready() { return initialized; }

void init_peripherals() {
    if (initialized)
        return;
    if constexpr (cfg::spi_hub || cfg::can) {
        for (unsigned i = 0; i < selects.size(); ++i)
            if (i == 4 ? cfg::can : cfg::spi_hub)
                output(selects[i], true);
        spi_init(spi1, cfg::spi_hz);
        for (unsigned pin : {8u, 10u, 11u})
            gpio_set_function(pin, GPIO_FUNC_SPI);
        if constexpr (cfg::can) {
            gpio_init(expansion_interrupt);
            gpio_pull_up(expansion_interrupt);
        }
    }
    if constexpr (cfg::rs485) {
        output(direction, false);
        uart_init(uart0, cfg::baud);
        constexpr auto parity = cfg::active.parity == cfg::Parity::even  ? UART_PARITY_EVEN
                                : cfg::active.parity == cfg::Parity::odd ? UART_PARITY_ODD
                                                                         : UART_PARITY_NONE;
        uart_set_format(uart0, 8, cfg::active.stop_bits, parity);
        gpio_set_function(12, GPIO_FUNC_UART);
        gpio_set_function(13, GPIO_FUNC_UART);
    }
    if constexpr (cfg::rp_i2c) {
        i2c_init(i2c1, cfg::i2c_hz);
        for (unsigned pin : {18u, 19u}) {
            gpio_set_function(pin, GPIO_FUNC_I2C);
            gpio_pull_up(pin);
        }
    }
    initialized = true;
}

bool link_selected() { return !gpio_get(1); }

bool queue_reply(std::uint8_t value) {
    if (link_selected() || gpio_get(ready) || !spi_is_writable(spi0))
        return false;
    spi_get_hw(spi0)->dr = value;
    gpio_put(ready, true);
    return true;
}

bool take_request(std::uint8_t &value) {
    if (!spi_is_readable(spi0))
        return false;
    gpio_put(ready, false);
    value = static_cast<std::uint8_t>(spi_get_hw(spi0)->dr);
    return true;
}

bool expansion_irq() { return initialized && cfg::can && !gpio_get(expansion_interrupt); }

bool expansion_exchange(unsigned slot, Bytes tx, Buffer rx) {
    if (!initialized || !(slot == 4 ? cfg::can : cfg::spi_hub) || slot >= selects.size() || tx.empty() ||
        tx.size() != rx.size())
        return false;
    gpio_put(selects[slot], false);
    int count = spi_write_read_blocking(spi1, tx.data(), rx.data(), tx.size());
    gpio_put(selects[slot], true);
    return count >= 0 && static_cast<std::size_t>(count) == tx.size();
}

bool expansion_exchange(unsigned slot, Bytes tx, Buffer rx, rpesp::SpiSettings settings) {
    if (!initialized || !cfg::spi_hub || slot >= 4 || !settings.valid() || tx.empty() ||
        tx.size() != rx.size())
        return false;
    // Change clock polarity only with all slaves deselected. Restore CAN's defaults.
    if (settings.khz)
        spi_set_baudrate(spi1, settings.khz * 1000u);
    if (settings.mode)
        spi_set_format(spi1, 8, settings.mode & 2 ? SPI_CPOL_1 : SPI_CPOL_0,
                       settings.mode & 1 ? SPI_CPHA_1 : SPI_CPHA_0, SPI_MSB_FIRST);
    const bool ok = expansion_exchange(slot, tx, rx);
    if (settings.mode)
        spi_set_format(spi1, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    if (settings.khz)
        spi_set_baudrate(spi1, cfg::spi_hz);
    return ok;
}

int i2c_write(I2c bus, std::uint8_t address, Bytes data) {
    if (!initialized || !cfg::rp_i2c || bus != I2c::bus1 || address < 8 || address > 0x77 ||
        data.empty())
        return PICO_ERROR_INVALID_ARG;
    return i2c_write_timeout_us(controller(bus), address, data.data(), data.size(), false,
                                bus_timeout_us);
}

int i2c_read(I2c bus, std::uint8_t address, Buffer data) {
    if (!initialized || !cfg::rp_i2c || bus != I2c::bus1 || address < 8 || address > 0x77 ||
        data.empty())
        return PICO_ERROR_INVALID_ARG;
    return i2c_read_timeout_us(controller(bus), address, data.data(), data.size(), false,
                               bus_timeout_us);
}

int i2c_write_read(I2c bus, std::uint8_t address, Bytes prefix, Buffer data) {
    if (!initialized || !cfg::rp_i2c || bus != I2c::bus1 || address < 8 || address > 0x77 ||
        prefix.empty() || data.empty())
        return PICO_ERROR_INVALID_ARG;
    auto *port = controller(bus);
    auto result =
        i2c_write_timeout_us(port, address, prefix.data(), prefix.size(), true, bus_timeout_us);
    if (result < 0)
        return result;
    return i2c_read_timeout_us(port, address, data.data(), data.size(), false, bus_timeout_us);
}

bool rs485_pending() { return initialized && cfg::rs485 && uart_is_readable(uart0); }

void rs485_write(Bytes data) {
    if (!initialized || !cfg::rs485)
        return;
    if (data.empty())
        return;
    gpio_put(direction, true);
    uart_write_blocking(uart0, data.data(), data.size());
    uart_tx_wait_blocking(uart0);
    gpio_put(direction, false);
}

std::size_t rs485_read(Buffer data) {
    if (!initialized || !cfg::rs485)
        return 0;
    std::size_t n = 0;
    while (n < data.size() && uart_is_readable(uart0))
        data[n++] = uart_getc(uart0);
    return n;
}

bool relay_level(unsigned channel, bool high) {
    if (!cfg::relays || channel >= rpesp::relay_channels)
        return false;
    auto pin = 20 + channel;
    gpio_put(pin, high);
    gpio_set_function(pin, GPIO_FUNC_SIO);
    gpio_set_dir(pin, GPIO_OUT);
    return true;
}

bool pwm_level(unsigned channel, std::uint16_t duty) {
    if (!cfg::pwm || channel >= pwm_pins.size())
        return false;
    auto pin = pwm_pins[channel];
    auto slice = pwm_gpio_to_slice_num(pin);
    pwm_set_wrap(slice, 65535);
    pwm_set_gpio_level(pin, duty);
    gpio_set_function(pin, GPIO_FUNC_PWM);
    pwm_set_enabled(slice, true);
    return true;
}
} // namespace board

namespace board {
static bool spare(unsigned p) { return cfg::gpio_allowed(p); }

bool gpio_input(unsigned p) {
    if (!cfg::gpio || !spare(p))
        return false;
    gpio_init(p);
    return true;
}

bool gpio_output(unsigned p, bool high) {
    if (!cfg::gpio || !spare(p))
        return false;
    if (gpio_get_function(p) == GPIO_FUNC_SIO && gpio_is_dir_out(p))
        gpio_put(p, high);
    else
        output(p, high);
    return true;
}

bool gpio_read(unsigned p, bool &high) {
    if (!cfg::gpio || !spare(p))
        return false;
    high = gpio_get(p);
    return true;
}
} // namespace board
