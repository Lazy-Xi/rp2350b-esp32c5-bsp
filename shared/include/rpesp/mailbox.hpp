#pragma once

#include "capabilities.hpp"
#include "message.hpp"
#include <algorithm>

namespace rp_wire {
inline constexpr Byte mail_pending = 8, mail_supported = 16;
using MailFrame = std::array<Byte, 15 + rpesp::Message{}.payload.size()>;
static_assert(MailFrame{}.size() + 5 == Packet::capacity);

// One outstanding head in each direction. Acknowledgements mean queued, not processed.
class Mailbox {
    struct Queue {
        std::array<rpesp::Message, rpesp::event_capacity> items{};
        unsigned head{}, count{};

        bool push(const rpesp::Message &msg) {
            if (count == items.size())
                return false;
            items[(head + count) % items.size()] = msg;
            ++count;
            return true;
        }

        void pop() {
            head = (head + 1) % items.size();
            --count;
        }
    } tx, rx;

    uint32_t id{}, received{};

public:
    bool full() const { return rx.count == rx.items.size(); }

    unsigned pending() const { return tx.count; }

    template <class Seed> bool send(const rpesp::Message &msg, Seed seed) {
        if (msg.size > msg.payload.size() || !tx.push(msg))
            return false;
        if (!id) {
            id = seed();
            if (!id)
                id = 1;
        }
        return true;
    }

    bool next(rpesp::Message &msg) {
        if (!rx.count)
            return false;
        msg = rx.items[rx.head];
        rx.pop();
        return true;
    }

    MailFrame frame() const {
        MailFrame b{};
        rpesp::put32(b.data(), received);
        if (tx.count) {
            const auto &msg = tx.items[tx.head];
            rpesp::put32(&b[4], id);
            b[8] = Byte(msg.type);
            b[9] = Byte(msg.type >> 8);
            rpesp::put32(&b[10], msg.value);
            b[14] = msg.size;
            std::copy_n(msg.payload.begin(), msg.size, b.begin() + 15);
        }
        return b;
    }

    bool accept(const MailFrame &b) {
        const auto ack = rpesp::get32(b.data()), incoming = rpesp::get32(&b[4]);
        if (b[14] > rpesp::Message{}.payload.size() || (!incoming && b[14]))
            return false;
        if (tx.count && ack == id) {
            tx.pop();
            if (!++id)
                id = 1;
        }
        if (incoming && incoming != received) {
            rpesp::Message msg;
            msg.type = uint16_t(b[8] | unsigned(b[9]) << 8);
            msg.value = rpesp::get32(&b[10]);
            msg.size = b[14];
            std::copy_n(b.begin() + 15, msg.size, msg.payload.begin());
            // Withhold ACK while full. The sender retains and offers the same head.
            if (rx.push(msg))
                received = incoming;
        }
        return true;
    }
};
} // namespace rp_wire
