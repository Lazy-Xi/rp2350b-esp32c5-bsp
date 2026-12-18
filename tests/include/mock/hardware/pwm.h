#pragma once

inline unsigned pwm_gpio_to_slice_num(unsigned pin) { return pin / 2; }

inline void pwm_set_wrap(unsigned, unsigned) {}

inline void pwm_set_gpio_level(unsigned, unsigned) {}

inline void pwm_set_enabled(unsigned, bool) {}
