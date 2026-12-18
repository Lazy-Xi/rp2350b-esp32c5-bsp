#include "rpesp/can.hpp"
#include "rpesp/rp_wire.hpp"
#include <cassert>
#include <cstdio>

using namespace rp_wire;

int main() {
    Slave slave;
    unsigned calls{};
    auto step = [&](Byte b) {
        return slave.step(b, [&](Packet p) {
            ++calls;
            return p;
        });
    };
    auto submit = [&](Packet p) {
        step(start);
        for (unsigned i = 0; i < p.size; ++i) {
            step(digit | (p.bytes[i] >> 4));
            step(digit | (p.bytes[i] & 15));
        }
        Packet r;
        r.bytes[0] = step(commit);
        r.size = 1;
        while (r.size < 4 || r.size < 5u + r.bytes[3]) {
            assert(r.size < Packet::capacity);
            r.bytes[r.size++] = step(0);
        }
        assert(r.valid());
        return r;
    };
    Packet p;
    for (unsigned n = 0; n <= 35; n++) {
        for (unsigned i = 0; i < n; i++)
            p.bytes[4 + i] = Byte(i * 17);
        p.seal(n, Op::spi, Status::ok, n);
        step(start);
        step(digit);
        auto r = submit(p);
        assert(r.size == p.size &&
               std::equal(p.bytes.begin(), p.bytes.begin() + p.size, r.bytes.begin()));
        for (unsigned i = 0; i < p.size * 8; i++) {
            Packet bad = p;
            bad.bytes[i / 8] ^= 1 << (i % 8);
            assert(submit(bad).bytes[2] == Byte(Status::bad_frame));
        }
        assert(calls == n + 1);
    }
    p.seal(1, Op::info, Status::ok, 36);
    assert(!p.valid());
    using namespace rpesp;
    std::array<Byte, 256> regs{};
    auto spi = [&](std::span<const Byte> tx, std::span<Byte> rx) {
        switch (tx[0]) {
        case 0xc0:
            regs[14] = 128;
            break;
        case 3:
            std::copy_n(regs.begin() + tx[1], tx.size() - 2, rx.begin() + 2);
            break;
        case 2:
            std::copy(tx.begin() + 2, tx.end(), regs.begin() + tx[1]);
            break;
        case 5:
            regs[tx[1]] = (regs[tx[1]] & ~tx[2]) | tx[3];
            regs[14] = regs[15];
            break;
        case 0x40:
            std::copy(tx.begin() + 1, tx.end(), regs.begin() + 0x61);
            break;
        case 0x81:
            regs[0x2c] = 1;
            break;
        default:
            return false;
        }
        return true;
    };
    Mcp2515 can(spi, [](unsigned) {});
    assert(can.begin(333) == CanResult::invalid);
    assert(can.begin(500, false) == CanResult::ok);
    for (unsigned id : {0u, 0x7ffu, 0x1234567u, 0x1fffffffu}) {
        Frame a{id, id > 2047, false, 8, {0, 1, 2, 3, 4, 5, 6, 7}}, b{};
        assert(can.send(a) == CanResult::ok);
        assert(can.receive(b) == CanResult::ok);
        assert(a.id == b.id && a.extended == b.extended && a.length == b.length && a.data == b.data);
        assert(can.receive(b) == CanResult::empty);
    }
    std::puts("PASS: 36 lengths, 6480 single-bit errors, resync, CAN IDs");
}
