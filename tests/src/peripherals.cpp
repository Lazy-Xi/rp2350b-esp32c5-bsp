#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "hardware/spi.h"
#include "hardware/uart.h"
#include "rpesp.hpp"
#include "rpesp/bsp.h"
#include <cassert>
#include <cstdio>

int main() {
    static_assert(!cfg::rp_i2c && cfg::can && cfg::spi_hub && cfg::rs485);
    assert(rpesp_platform() == RPESP_RP2350 && rpesp_init() == RPESP_OK);
    assert(rpesp_recover() == RPESP_UNSUPPORTED);
    assert(rpesp_set_flags(123) == RPESP_OK);
    rpesp_capabilities caps{};
    assert(rpesp_get_capabilities(&caps) == RPESP_OK && !caps.ready && !(caps.features & RPESP_RP_I2C));
    uint8_t tx[]{42}, rx[1]{};
    assert(!rpesp::peripherals_ready());
    assert(!board::expansion_exchange(0, tx, rx));
    rpesp::init_peripherals();
    rpesp::init_peripherals();
    assert(rpesp::peripherals_ready());
    assert(rpesp_get_capabilities(&caps) == RPESP_OK && caps.ready);
    assert(rpesp_spi(1, 3, 2000, tx, rx, 1) == RPESP_OK && rx[0] == 42);
    assert(rpesp_i2c(0x40, tx, 1, nullptr, 0) == RPESP_UNSUPPORTED);
    assert(i2c_starts == 0 && spi_starts[1] == 1 && uart_starts == 1);
    assert(board::expansion_exchange(0, tx, rx) && rx[0] == tx[0]);
    auto chip = board::spi_device(1, {3, 2000});
    assert(chip.write_read(tx, rx, 0x5a) && rx[0] == 0x5a);
    assert(mode_during == 3 && speed_during == 2000000 && mode == 0 && speed == cfg::spi_hz);
    assert(board::expansion_exchange(4, tx, rx));
    gpio_put(cfg::active.can_irq, false);
    assert(board::expansion_irq());
    assert(bits == 8 && stops == 2 && parity == UART_PARITY_EVEN);
    board::rs485_write(tx);
    assert(sent == 1 && !gpio_get(cfg::active.rs485_dir));
    puts("PASS: RP manual initialization without I2C, SPI, CAN IRQ and RS485");
}
