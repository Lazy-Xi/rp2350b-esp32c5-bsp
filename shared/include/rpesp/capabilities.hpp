#pragma once

#include "protocol.hpp"
#include "rp_wire.hpp"
#include "rpesp/config/settings.hpp"

namespace rpesp {
// Board configuration mirrors the common project header. C5-local options describe
// the intended configuration, not a measurement made by the RP.
struct Capabilities {
    uint8_t schema = 1, version = protocol_version, max_transfer = rp_wire::max_i2c;
    uint8_t spi_slots = cfg::spi_hub ? 4 : 0;
    bool ready = false;
    cfg::Options options = cfg::active;
};

using CapabilityBytes = std::array<uint8_t, 35>;
static_assert(CapabilityBytes{}.size() + 5 == rp_wire::Packet::capacity);

inline void put32(uint8_t *p, uint32_t value) {
    for (unsigned i = 0; i < 4; ++i)
        p[i] = uint8_t(value >> (8 * i));
}

inline uint32_t get32(const uint8_t *p) {
    uint32_t value{};
    for (unsigned i = 0; i < 4; ++i)
        value |= uint32_t(p[i]) << (8 * i);
    return value;
}

inline CapabilityBytes encode(const Capabilities &c) {
    const auto &o = c.options;
    CapabilityBytes b{c.schema, c.version, c.max_transfer, c.spi_slots};
    b[4] = o.spi_hub | o.can << 1 | o.rs485 << 2 | o.rp_i2c << 3 | o.esp_i2c << 4 | o.ina226 << 5 |
           o.relays << 6 | o.pwm << 7;
    b[5] = o.gpio | o.auto_init << 1 | o.listen_only << 2 | o.reuse_disabled_gpio << 3 | c.ready << 4 |
           unsigned(o.parity) << 5 | (o.stop_bits == 2) << 7;
    put32(&b[6], o.link_hz);
    put32(&b[10], o.spi_hz);
    put32(&b[14], o.baud);
    put32(&b[18], o.i2c_hz);
    put32(&b[22], o.shunt_microohms);
    b[26] = uint8_t(o.can_kbps);
    b[27] = uint8_t(o.can_kbps >> 8);
    for (unsigned i = 0; i < 4; ++i)
        b[28 + i] = uint8_t(o.hub_cs[i]);
    b[32] = uint8_t(o.can_cs);
    b[33] = uint8_t(o.can_irq);
    b[34] = uint8_t(o.rs485_dir);
    return b;
}

inline Capabilities decode(const CapabilityBytes &b) {
    Capabilities c{b[0], b[1], b[2], b[3], bool(b[5] & 16)};
    auto &o = c.options;
    o.spi_hub = b[4] & 1;
    o.can = b[4] & 2;
    o.rs485 = b[4] & 4;
    o.rp_i2c = b[4] & 8;
    o.esp_i2c = b[4] & 16;
    o.ina226 = b[4] & 32;
    o.relays = b[4] & 64;
    o.pwm = b[4] & 128;
    o.gpio = b[5] & 1;
    o.auto_init = b[5] & 2;
    o.listen_only = b[5] & 4;
    o.reuse_disabled_gpio = b[5] & 8;
    o.parity = static_cast<cfg::Parity>((b[5] >> 5) & 3);
    o.stop_bits = 1 + (b[5] >> 7);
    o.link_hz = get32(&b[6]);
    o.spi_hz = get32(&b[10]);
    o.baud = get32(&b[14]);
    o.i2c_hz = get32(&b[18]);
    o.shunt_microohms = get32(&b[22]);
    o.can_kbps = b[26] | unsigned(b[27]) << 8;
    for (unsigned i = 0; i < 4; ++i)
        o.hub_cs[i] = b[28 + i];
    o.can_cs = b[32];
    o.can_irq = b[33];
    o.rs485_dir = b[34];
    return c;
}
} // namespace rpesp
