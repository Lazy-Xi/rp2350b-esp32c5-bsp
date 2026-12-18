#pragma once

#include <cstddef>
#include <cstdint>

constexpr unsigned uart0 = 0;

enum { UART_PARITY_NONE, UART_PARITY_EVEN, UART_PARITY_ODD };

inline unsigned uart_starts{}, sent{}, bits{}, stops{}, parity{};

inline void uart_set_format(unsigned, unsigned width, unsigned stop, unsigned check) {
    bits = width;
    stops = stop;
    parity = check;
}

inline void uart_init(unsigned, unsigned) { ++uart_starts; }

inline void uart_write_blocking(unsigned, const uint8_t *, size_t n) { sent += n; }

inline void uart_tx_wait_blocking(unsigned) {}

inline bool uart_is_readable(unsigned) { return false; }

inline uint8_t uart_getc(unsigned) { return 0; }
