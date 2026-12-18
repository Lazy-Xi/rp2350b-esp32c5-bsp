#pragma once

#include <algorithm>
#include <cstdint>

constexpr unsigned spi0 = 0, spi1 = 1;
inline unsigned spi_starts[2]{};

inline struct SpiRegs {
    unsigned dr;
} spi_regs{};

inline SpiRegs *spi_get_hw(unsigned) { return &spi_regs; }

enum { SPI_CPOL_0 = 0, SPI_CPOL_1 = 1, SPI_CPHA_0 = 0, SPI_CPHA_1 = 1, SPI_MSB_FIRST = 0 };

inline unsigned speed{}, mode{}, mode_during{}, speed_during{};

inline void spi_set_baudrate(unsigned, unsigned hz) { speed = hz; }

inline void spi_set_format(unsigned, unsigned, unsigned pol, unsigned pha, unsigned) {
    mode = 2 * pol + pha;
}

inline void spi_init(unsigned port, unsigned) { ++spi_starts[port]; }

inline void spi_set_slave(unsigned, bool) {}

inline bool spi_is_readable(unsigned) { return false; }

inline bool spi_is_writable(unsigned) { return true; }

inline int spi_write_read_blocking(unsigned, const uint8_t *tx, uint8_t *rx, size_t n) {
    mode_during = mode;
    speed_during = speed;
    std::copy_n(tx, n, rx);
    return n;
}
