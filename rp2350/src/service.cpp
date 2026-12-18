#include "board.hpp"
#include "pico/error.h"
#include "pico/rand.h"
#include "rpesp/capabilities.hpp"
#include "rpesp/features.hpp"
#include "rpesp/mailbox.hpp"
#include "rpesp/rp_wire.hpp"
#include <algorithm>
#include <array>

namespace {
using namespace rp_wire;
uint32_t event_flags{};
Mailbox mailbox;

struct Output {
    bool configured{};
    std::uint16_t level{};
};

std::array<Output, rpesp::relay_channels> relays{};
std::array<Output, rpesp::pwm_channels> pwm{};

Packet dispatch(const Packet &req) {
    Packet reply;
    auto op = static_cast<Op>(req.bytes[1]);
    auto n = req.bytes[3];
    const auto *args = req.bytes.data() + 4;
    auto *data = reply.bytes.data() + 4;
    unsigned length = 0;
    auto status = Status::invalid;
    if (!enabled(op, {args, n}) ||
        (!board::peripherals_ready() && (op == Op::spi || op == Op::spi_device || op == Op::i2c ||
                                         op == Op::serial_tx || op == Op::serial_rx || op == Op::irq))) {
        reply.seal(req.bytes[0], op, Status::unsupported, 0);
        return reply;
    }
    switch (op) {
    case Op::capabilities:
        if (!n) {
            rpesp::Capabilities caps;
            caps.ready = board::peripherals_ready();
            const auto bytes = rpesp::encode(caps);
            std::copy(bytes.begin(), bytes.end(), data);
            length = bytes.size();
            status = Status::ok;
        }
        break;
    case Op::mail:
        if (n == MailFrame{}.size()) {
            MailFrame input{};
            std::copy_n(args, n, input.begin());
            if (mailbox.accept(input)) {
                const auto output = mailbox.frame();
                std::copy(output.begin(), output.end(), data);
                length = output.size();
                status = Status::ok;
            }
        }
        break;
    case Op::events:
        if (!n) {
            data[0] = board::peripherals_ready() | (cfg::can && board::expansion_irq()) << 1 |
                      (cfg::rs485 && board::rs485_pending()) << 2;
            data[0] |= mail_supported | wake_supported;
            if (mailbox.pending())
                data[0] |= mail_pending;
            rpesp::put32(data + 1, event_flags);
            length = 5;
            status = Status::ok;
        }
        break;
    case Op::info:
        if (n == 0) {
            data[0] = rpesp::protocol_version;
            data[1] = cfg::relays ? relays.size() : 0;
            data[2] = cfg::pwm ? pwm.size() : 0;
            data[3] = cfg::rp_i2c; // I2C controllers
            length = 4;
            status = Status::ok;
        }
        break;
    case Op::relay_set:
        if (n == 2 && args[0] < relays.size() && args[1] <= 1 && board::relay_level(args[0], args[1])) {
            relays[args[0]] = {true, args[1]};
            status = Status::ok;
        }
        break;
    case Op::pwm_set:
        if (n == 3 && args[0] < pwm.size()) {
            auto duty = static_cast<std::uint16_t>(args[1] | (args[2] << 8));
            if (board::pwm_level(args[0], duty)) {
                pwm[args[0]] = {true, duty};
                status = Status::ok;
            }
        }
        break;
    case Op::relay_get:
    case Op::pwm_get: {
        auto outputs = op == Op::relay_get ? std::span<Output>(relays) : std::span<Output>(pwm);
        if (n == 1 && args[0] < outputs.size()) {
            const auto value = outputs[args[0]];
            data[0] = value.configured;
            data[1] = static_cast<Byte>(value.level);
            data[2] = static_cast<Byte>(value.level >> 8);
            length = 3;
            status = Status::ok;
        }
        break;
    }
    case Op::i2c: {
        if (n < 3 || args[0] != 1 || args[1] < 8 || args[1] > 0x77 || args[2] > max_i2c)
            break;
        auto bus = args[0] ? board::I2c::bus1 : board::I2c::bus0;
        board::Bytes tx(args + 3, n - 3);
        board::Buffer rx(data, args[2]);
        if (tx.empty() && rx.empty())
            break;
        int count;
        if (tx.empty())
            count = board::i2c_read(bus, args[1], rx);
        else if (rx.empty())
            count = board::i2c_write(bus, args[1], tx);
        else
            count = board::i2c_write_read(bus, args[1], tx, rx);
        if (count == static_cast<int>(rx.empty() ? tx.size() : rx.size())) {
            length = rx.size();
            status = Status::ok;
        } else
            status = count == PICO_ERROR_TIMEOUT ? Status::timeout : Status::io;
        break;
    }
    case Op::spi_device:
        if (n >= 4 && n <= 35 && args[0] < 16) {
            const rpesp::SpiSettings settings{unsigned(args[0] >> 2), args[1] | unsigned(args[2]) << 8};
            if (board::expansion_exchange(args[0] & 3, {args + 3, unsigned(n - 3)},
                                          {data, unsigned(n - 3)}, settings)) {
                length = n - 3;
                status = Status::ok;
            } else
                status = Status::io;
        }
        break;
    case Op::spi:
        if (n >= 2 && n <= 33 && args[0] < 5) {
            if (board::expansion_exchange(args[0], {args + 1, unsigned(n - 1)},
                                          {data, unsigned(n - 1)})) {
                length = n - 1;
                status = Status::ok;
            } else
                status = Status::io;
        }
        break;
    case Op::serial_tx:
        if (n && n <= 32) {
            board::rs485_write({args, n});
            status = Status::ok;
        }
        break;
    case Op::serial_rx:
        if (n == 1 && args[0] && args[0] <= 32) {
            data[0] = board::rs485_read({data + 1, args[0]});
            length = 1 + args[0];
            status = Status::ok;
        }
        break;
    case Op::pin:
        if (n == 2 && args[1] <= 3) {
            bool high{};
            bool ok = args[1] == 0   ? board::gpio_read(args[0], high)
                      : args[1] == 1 ? board::gpio_input(args[0])
                                     : board::gpio_output(args[0], args[1] == 3);
            if (ok) {
                data[0] = high;
                length = 1;
                status = Status::ok;
            }
        }
        break;
    case Op::irq:
        if (!n) {
            data[0] = board::expansion_irq();
            length = 1;
            status = Status::ok;
        }
        break;
    default:
        status = Status::unsupported;
    }
    reply.seal(req.bytes[0], op, status, length);
    return reply;
}
} // namespace

void board::set_event_flags(uint32_t flags) { event_flags = flags; }

bool board::send_event(const rpesp::Message &msg) { return mailbox.send(msg, get_rand_32); }

bool board::next_event(rpesp::Message &msg) { return mailbox.next(msg); }

unsigned board::pending_events() { return mailbox.pending(); }

void board::poll() {
    static rp_wire::Slave link;
    static uint8_t reply{};
    static bool pending = true;
    // After the C5 parks the idle link, withhold the next dummy byte (READY low).
    // The CS assertion that delivered PARK must end before a new one can wake us.
    static bool parked{}, released{};
    if (parked) {
        const bool selected = link_selected();
        if (!selected)
            released = true;
        if (!mailbox.pending() && !(released && selected))
            return;
        parked = false;
    }
    if (pending && queue_reply(reply))
        pending = false;
    uint8_t request{};
    if (!pending && take_request(request)) {
        if (request == rp_wire::park && link.idle()) {
            parked = true;
            released = false;
            reply = 0;
        } else {
            reply = link.step(request, dispatch);
        }
        pending = true;
    }
}
