#pragma once

#include "rpesp/config/settings.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <span>

namespace rpesp {
struct Frame {
    uint32_t id{};
    bool extended{}, remote{};
    uint8_t length{};
    std::array<uint8_t, 8> data{};
};

enum class CanResult { ok, busy, empty, invalid, io, mode_error };

// Transfer(tx,rx) asserts CS once. Delay(ms) must wait at least ms milliseconds.
template <class Transfer, class Delay> class Mcp2515 {
    Transfer transfer;
    Delay wait;
    using B = uint8_t;
    using R = CanResult;

    bool exchange(std::span<const B> tx) {
        B rx[16]{};
        return transfer(tx, std::span(rx).first(tx.size()));
    }

    bool read(B address, B &value) {
        B tx[]{3, address, 0}, rx[3]{};
        if (!transfer(tx, rx))
            return false;
        value = rx[2];
        return true;
    }

    bool modify(B address, B mask, B value) {
        B tx[]{5, address, mask, value};
        return exchange(tx);
    }

public:
    Mcp2515(Transfer spi, Delay delay) : transfer(spi), wait(delay) {}

    // 16 MHz, 16 time quanta, sample at 75%. Default listen-only.
    R begin(unsigned kbps = cfg::can_kbps, bool listen = cfg::listen_only) {
        if (!cfg::can)
            return R::invalid;
        if (kbps != 125 && kbps != 250 && kbps != 500)
            return R::invalid;
        B reset[]{0xc0};
        if (!exchange(reset))
            return R::io;
        wait(5);
        B state{};
        if (!read(0x0e, state) || (state & 0xe0) != 0x80)
            return R::mode_error;
        B timing[]{2, 0x28, 3, 0xba, B(500 / kbps - 1), 3, 0};
        B rx0[]{2, 0x60, 0x64}, rx1[]{2, 0x70, 0x60};
        B mode = listen ? 0x60 : 0;
        if (!exchange(timing) || !exchange(rx0) || !exchange(rx1) || !modify(0x0f, 0xe0, mode))
            return R::io;
        wait(5);
        return read(0x0e, state) && (state & 0xe0) == mode ? R::ok : R::mode_error;
    }

    // Queued in TXB0. This does not imply ACK.
    R send(const Frame &f) {
        if (f.length > 8 || f.id > (f.extended ? 0x1fffffffu : 0x7ffu))
            return R::invalid;
        B ctrl{};
        if (!read(0x30, ctrl))
            return R::io;
        if (ctrl & 8)
            return R::busy;
        auto sid = f.extended ? f.id >> 18 : f.id;
        B tx[14]{0x40,         B(sid >> 3), B((sid << 5) | (f.extended ? 8 | ((f.id >> 16) & 3) : 0)),
                 B(f.id >> 8), B(f.id),     B(f.length | (f.remote ? 0x40 : 0))};
        std::copy_n(f.data.begin(), f.length, tx + 6);
        B rts[]{0x81};
        return exchange(std::span(tx).first(6 + f.length)) && exchange(rts) ? R::ok : R::io;
    }

    R receive(Frame &frame) {
        B flags{};
        if (!read(0x2c, flags))
            return R::io;
        if (!(flags & 3))
            return R::empty;
        B base = (flags & 1) ? 0x60 : 0x70;
        B tx[16]{3, base}, rx[16]{};
        if (!transfer(tx, rx))
            return R::io;
        Frame f{};
        f.extended = rx[4] & 8;
        f.remote = rx[2] & 8;
        f.id = (uint32_t(rx[3]) << 3) | (rx[4] >> 5);
        if (f.extended)
            f.id = (f.id << 18) | ((rx[4] & 3u) << 16) | (rx[5] << 8) | rx[6];
        f.length = std::min<unsigned>(8, rx[7] & 15);
        if (!f.remote)
            std::copy_n(rx + 8, f.length, f.data.begin());
        if (!modify(0x2c, base == 0x60 ? 1 : 2, 0))
            return R::io;
        frame = f;
        return R::ok;
    }
};
} // namespace rpesp
