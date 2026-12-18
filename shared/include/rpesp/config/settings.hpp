#pragma once

#include <array>

#if defined(RPESP_LINK)
#include "link.hpp"
#elif defined(RPESP_CUSTOM)
#include "custom.hpp"
#else
#include "board.hpp"
#endif

namespace cfg {
enum class Parity : unsigned { none, even, odd };

struct Options {
    bool spi_hub = preset::spi_hub;
    bool can = preset::can;
    bool rs485 = preset::rs485;
    bool rp_i2c = preset::rp_i2c;
    bool esp_i2c = preset::esp_i2c;
    bool ina226 = preset::ina226;
    bool relays = preset::relays;
    bool pwm = preset::pwm;
    bool gpio = preset::gpio;
    bool auto_init = preset::auto_init;

    unsigned link_hz = 500000, spi_hz = 500000, baud = 115200, i2c_hz = 100000;
    unsigned shunt_microohms = 5000, can_kbps = 500;
    bool listen_only = true;

    std::array<unsigned, 4> hub_cs{6, 7, 9, 15};
    unsigned can_cs = 5, can_irq = 29, rs485_dir = 14;
    bool reuse_disabled_gpio = false;

    Parity parity = Parity::none;
    unsigned stop_bits = 1;
};
} // namespace cfg

#ifdef RPESP_CONFIG_FILE
#include RPESP_CONFIG_FILE
#endif

namespace cfg {
#ifdef RPESP_CONFIG_FILE
inline constexpr auto active = rpesp_config(Options{});
#else
inline constexpr Options active{};
#endif

inline constexpr auto spi_hub = active.spi_hub;
inline constexpr auto can = active.can;
inline constexpr auto rs485 = active.rs485;
inline constexpr auto rp_i2c = active.rp_i2c;
inline constexpr auto esp_i2c = active.esp_i2c;
inline constexpr auto ina226 = active.ina226;
inline constexpr auto relays = active.relays;
inline constexpr auto pwm = active.pwm;
inline constexpr auto gpio = active.gpio;
inline constexpr auto auto_init = active.auto_init;
inline constexpr auto link_hz = active.link_hz;
inline constexpr auto spi_hz = active.spi_hz;
inline constexpr auto baud = active.baud;
inline constexpr auto i2c_hz = active.i2c_hz;
inline constexpr auto shunt_microohms = active.shunt_microohms;
inline constexpr auto can_kbps = active.can_kbps;
inline constexpr auto listen_only = active.listen_only;

constexpr bool available(unsigned p) { return p == 31 || p == 33 || (p >= 35 && p <= 47); }

constexpr bool control_pin(unsigned p) {
    return p == 5 || p == 6 || p == 7 || p == 9 || p == 14 || p == 15 || p == 29 || available(p);
}

constexpr bool pins_valid() {
    bool used[48]{};
    auto take = [&](unsigned p) {
        if (!control_pin(p) || used[p])
            return false;
        used[p] = true;
        return true;
    };
    if (spi_hub)
        for (auto p : active.hub_cs)
            if (!take(p))
                return false;
    if (can && (!take(active.can_cs) || !take(active.can_irq)))
        return false;
    return !rs485 || take(active.rs485_dir);
}

static_assert(pins_valid(), "RPESP control pin is reserved or assigned twice");

constexpr bool gpio_allowed(unsigned p) {
    if (!gpio)
        return false;
    if (spi_hub)
        for (auto pin : active.hub_cs)
            if (p == pin)
                return false;
    if (can && (p == active.can_cs || p == active.can_irq))
        return false;
    if (rs485 && p == active.rs485_dir)
        return false;
    if (available(p))
        return true;
    if (!active.reuse_disabled_gpio)
        return false;
    return control_pin(p) || (!rs485 && (p == 12 || p == 13)) ||
           (!spi_hub && !can && (p == 8 || p == 10 || p == 11)) || (!rp_i2c && (p == 18 || p == 19)) ||
           (!relays && p >= 20 && p <= 27) || (!pwm && (p == 28 || p == 30 || p == 32 || p == 34));
}

static_assert(active.parity <= Parity::odd && (active.stop_bits == 1 || active.stop_bits == 2));
static_assert(!ina226 || esp_i2c, "INA226 requires ESP I2C");
static_assert(link_hz > 0 && spi_hz > 0 && baud > 0 && shunt_microohms > 0);
static_assert(i2c_hz > 0 && i2c_hz <= 400000);
static_assert(can_kbps == 125 || can_kbps == 250 || can_kbps == 500);
} // namespace cfg
