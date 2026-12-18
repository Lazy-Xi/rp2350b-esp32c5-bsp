#pragma once

#include <cstddef>
#include <cstdint>

constexpr int PICO_ERROR_INVALID_ARG = -5;

struct i2c_inst_t {};

inline i2c_inst_t ports[2], *i2c0 = ports, *i2c1 = ports + 1;
inline unsigned i2c_starts{};

inline void i2c_init(i2c_inst_t *, unsigned) { ++i2c_starts; }

inline int i2c_read_timeout_us(i2c_inst_t *, unsigned, uint8_t *, size_t n, bool, unsigned) { return n; }

inline int i2c_write_timeout_us(i2c_inst_t *, unsigned, const uint8_t *, size_t n, bool, unsigned) {
    return n;
}
