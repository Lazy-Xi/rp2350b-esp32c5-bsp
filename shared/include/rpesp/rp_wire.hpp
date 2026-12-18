#pragma once

#include <array>
#include <cstdint>

namespace rp_wire {
using Byte = std::uint8_t;
constexpr Byte start = 0xa5, commit = 0x5a, clock_reply = 0, digit = 0x10;
constexpr Byte park = 0xc3, wake_supported = 0x20;
constexpr unsigned max_i2c = 32;

enum class Op : Byte {
    info = 1,
    relay_get,
    relay_set,
    pwm_get,
    pwm_set,
    i2c,
    spi,
    serial_tx,
    serial_rx,
    pin,
    irq,
    capabilities,
    events,
    spi_device,
    mail
};

enum class Status : Byte { ok, invalid, unsupported, io, timeout, bad_frame };

// Wire bytes: sequence, opcode, status, data length, data, CRC-8/ATM.
struct Packet {
    static constexpr unsigned capacity = 4 + 3 + max_i2c + 1;
    std::array<Byte, capacity> bytes{};
    unsigned size = 0;

    void seal(Byte seq, Op op, Status status, unsigned len) {
        if (len > capacity - 5) {
            size = 0;
            return;
        }
        bytes[0] = seq;
        bytes[1] = static_cast<Byte>(op);
        bytes[2] = static_cast<Byte>(status);
        bytes[3] = static_cast<Byte>(len);
        size = 5 + len;
        bytes[size - 1] = crc();
    }

    Byte crc() const {
        Byte value = 0;
        for (unsigned i = 0; i + 1 < size; ++i) {
            value ^= bytes[i];
            for (int bit = 0; bit < 8; ++bit)
                value = static_cast<Byte>((value << 1) ^ ((value & 0x80) ? 0x07 : 0));
        }
        return value;
    }

    bool valid() const {
        return size >= 5 && size <= capacity && size == 5u + bytes[3] && crc() == bytes[size - 1];
    }
};

// A new start always discards the old request and any unread response.
class Slave {
    Packet request{}, response{};
    unsigned outgoing = 0;
    bool receiving = false, half = false;
    Byte upper{};

public:
    bool idle() const { return !receiving && outgoing >= response.size; }

    template <class Dispatch> Byte step(Byte in, Dispatch dispatch) {
        if (in == start) {
            request.size = response.size = outgoing = 0;
            receiving = true;
            half = false;
        } else if (in == commit && receiving) {
            receiving = false;
            if (!half && request.valid() && request.bytes[2] == 0)
                response = dispatch(request);
            else
                response.seal(request.bytes[0], static_cast<Op>(request.bytes[1]), Status::bad_frame, 0);
        } else if (receiving && (in & 0xf0) == digit && request.size < Packet::capacity) {
            if (half)
                request.bytes[request.size++] = upper | (in & 15);
            else
                upper = static_cast<Byte>(in << 4);
            half = !half;
        } else if (receiving) {
            receiving = false;
        }
        return outgoing < response.size ? response.bytes[outgoing++] : 0;
    }
};
} // namespace rp_wire
