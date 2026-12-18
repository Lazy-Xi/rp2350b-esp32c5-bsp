#pragma once

enum { GPIO_FUNC_SPI, GPIO_FUNC_I2C, GPIO_FUNC_UART, GPIO_FUNC_PWM, GPIO_FUNC_SIO, GPIO_OUT };

inline bool levels[48]{};

inline void gpio_init(unsigned) {}

inline void gpio_put(unsigned pin, bool high) { levels[pin] = high; }

inline bool gpio_get(unsigned pin) { return levels[pin]; }

inline void gpio_set_dir(unsigned, int) {}

inline void gpio_pull_up(unsigned pin) { levels[pin] = true; }

inline void gpio_set_function(unsigned, int) {}

inline int gpio_get_function(unsigned) { return GPIO_FUNC_SIO; }

inline bool gpio_is_dir_out(unsigned) { return false; }
