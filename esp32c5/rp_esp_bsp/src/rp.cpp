#include "rp.hpp"
#include "board.hpp"
#include "detail/wake.hpp"
#include "esp_random.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "rpesp/features.hpp"
#include "rpesp/mailbox.hpp"
#include "rpesp/rp_wire.hpp"
#include <algorithm>
#include <mutex>

namespace rp {
namespace {
using namespace rp_wire;
std::mutex link_mutex, event_mutex;
Mailbox mailbox;
Byte sequence{};
LinkStats stats;
std::array<Event, 16> events{};
unsigned head{}, count{};
bool offline{}, incompatible{}, push_mode{};
uint8_t levels{};
uint32_t flags{};

void emit(EventKind kind, uint32_t value = 0, esp_err_t error = ESP_OK) {
    std::lock_guard lock(event_mutex);
    if (count == events.size()) {
        head = (head + 1) % events.size();
        --count;
        ++stats.dropped_events;
    }
    events[(head + count++) % events.size()] = {kind, value, error};
}

void invalidate(esp_err_t err, bool mismatch) {
    if (!offline || mismatch != incompatible || err != stats.last_error)
        emit(mismatch ? EventKind::incompatible : EventKind::disconnected, 0, err);
    stats.connected = false;
    stats.push_supported = false;
    stats.last_error = err;
    offline = true;
    incompatible = mismatch;
    levels = 0;
    flags = 0;
}

esp_err_t transfer(Byte value, Byte &result, int64_t deadline) {
    if (esp_timer_get_time() >= deadline)
        return ESP_ERR_TIMEOUT;
    // Most byte boundaries take tens of microseconds. Yield on longer waits.
    for (unsigned spins = 0; !board::peer_ready(); ++spins) {
        if (esp_timer_get_time() >= deadline)
            return ESP_ERR_TIMEOUT;
        if (value == start && (spins == 8 || (spins > 8 && spins % 8 == 0))) {
            // Also works after the C5 alone rebooted while the RP was parked.
            board::wake::pulse_cs();
            esp_rom_delay_us(40);
        } else if (spins < 8)
            esp_rom_delay_us(10);
        else
            vTaskDelay(1);
    }
    return board::exchange(value, result);
}

// Keep READY interrupts off for the entire transaction, including inter-byte edges.
class Transaction {
    std::lock_guard<std::mutex> lock{link_mutex};

public:
    Transaction() {
        if (push_mode)
            board::wake::mask();
    }

    ~Transaction() {
        if (!push_mode || !stats.connected || !stats.push_supported)
            return;
        {
            std::lock_guard queue_lock(event_mutex);
            if (mailbox.full())
                return; // fall back to periodic sampling until drained
        }
        Byte ignored{};
        if (transfer(park, ignored, esp_timer_get_time() + 5000) != ESP_OK ||
            board::wake::arm() != ESP_OK)
            ++stats.wake_errors;
    }
};

// All *_locked functions require link_mutex. A valid peripheral error is not a link fault.
esp_err_t frame_locked(Op op, std::span<const Byte> args, std::span<Byte> output, bool &valid) {
    ++stats.requests;
    Packet req, res;
    std::copy(args.begin(), args.end(), req.bytes.begin() + 4);
    req.seal(++sequence, op, Status::ok, args.size());
    const auto deadline = esp_timer_get_time() + 2000000;
    Byte discarded{};
    auto send = [&](Byte b) { return transfer(b, discarded, deadline); };
    auto err = send(start);
    if (err != ESP_OK)
        return err;
    for (unsigned i = 0; i < req.size; ++i) {
        if ((err = send(digit | (req.bytes[i] >> 4))) != ESP_OK)
            return err;
        if ((err = send(digit | (req.bytes[i] & 15))) != ESP_OK)
            return err;
    }
    if ((err = send(commit)) != ESP_OK)
        return err;
    unsigned needed = 4;
    while (res.size < needed) {
        if ((err = transfer(clock_reply, res.bytes[res.size], deadline)) != ESP_OK)
            return err;
        if (++res.size == 4) {
            needed = 5u + res.bytes[3];
            if (needed > Packet::capacity)
                return ESP_ERR_INVALID_RESPONSE;
        }
    }
    if (!res.valid() || res.bytes[0] != sequence || res.bytes[1] != static_cast<Byte>(op))
        return ESP_ERR_INVALID_RESPONSE;
    const auto status = static_cast<Status>(res.bytes[2]);
    if (res.bytes[3] != (status == Status::ok ? output.size() : 0u) || status >= Status::bad_frame)
        return ESP_ERR_INVALID_RESPONSE;
    valid = true;
    switch (status) {
    case Status::invalid:
        return ESP_ERR_INVALID_ARG;
    case Status::unsupported:
        return ESP_ERR_NOT_SUPPORTED;
    case Status::io:
        return ESP_FAIL;
    case Status::timeout:
        return ESP_ERR_TIMEOUT;
    case Status::ok:
        break;
    default:
        return ESP_ERR_INVALID_RESPONSE;
    }

    std::copy_n(res.bytes.begin() + 4, output.size(), output.begin());
    return ESP_OK;
}

esp_err_t exchange_locked(Op op, std::span<const Byte> args, std::span<Byte> out) {
    // Only read-only management frames may be replayed. Even a sensor read can clear state.
    for (unsigned attempt = 0;; ++attempt) {
        bool valid = false;
        const auto err = frame_locked(op, args, out, valid);
        if (valid)
            return err;
        ++stats.faults;
        invalidate(err, false);
        if (attempt || (op != Op::info && op != Op::capabilities && op != Op::events))
            return err;
        ++stats.retries;
        vTaskDelay(1);
    }
}

esp_err_t negotiate_locked(rpesp::Capabilities &caps, Info *info = nullptr) {
    Byte raw[4]{};
    auto err = exchange_locked(Op::info, {}, raw);
    if (err != ESP_OK) {
        if (err == ESP_ERR_NOT_SUPPORTED || err == ESP_ERR_INVALID_ARG)
            invalidate(err, true);
        return err;
    }
    const Info peer{raw[0], raw[1], raw[2], raw[3]};
    if (info)
        *info = peer;
    err = check_info(peer);
    if (err != ESP_ERR_INVALID_VERSION) {
        const auto info_status = err;
        const auto faults_before = stats.faults;
        rpesp::CapabilityBytes data{};
        err = exchange_locked(Op::capabilities, {}, data);
        if (err == ESP_OK) {
            caps = rpesp::decode(data);
            err = rpesp::encode(caps) == data ? check_capabilities(caps) : ESP_ERR_INVALID_RESPONSE;
            if (err == ESP_OK)
                err = info_status;
        } else if (stats.faults != faults_before && err == stats.last_error) {
            return err;
        }
    }
    if (err != ESP_OK) {
        invalidate(err, true);
        return err;
    }
    if (!stats.connected) {
        if (offline)
            ++stats.recoveries;
        emit(EventKind::connected, caps.version);
    }
    stats.connected = true;
    offline = incompatible = false;
    stats.last_error = ESP_OK;
    return ESP_OK;
}

esp_err_t call(Op op, std::span<const Byte> args, std::span<Byte> output) {
    if (args.size() > Packet::capacity - 5)
        return ESP_ERR_INVALID_ARG;
    if (!enabled(op, args))
        return ESP_ERR_NOT_SUPPORTED;
    Transaction transaction;
    if (!stats.connected && op != Op::info) {
        rpesp::Capabilities caps;
        if (auto err = negotiate_locked(caps); err != ESP_OK)
            return err;
    }
    return exchange_locked(op, args, output);
}

esp_err_t read_output(Op op, unsigned channel, Output &state) {
    if (channel >= (op == Op::relay_get ? rpesp::relay_channels : rpesp::pwm_channels))
        return ESP_ERR_INVALID_ARG;
    const Byte args[]{static_cast<Byte>(channel)};
    Byte data[3]{};
    auto err = call(op, args, data);
    if (err == ESP_OK)
        state = {data[0] != 0, static_cast<std::uint16_t>(data[1] | (data[2] << 8))};
    return err;
}
} // namespace

esp_err_t read_info(Info &info) {
    Byte data[4]{};
    auto err = call(Op::info, {}, data);
    if (err == ESP_OK)
        info = {data[0], data[1], data[2], data[3]};
    return err;
}

esp_err_t probe(Info &info) {
    Transaction transaction;
    rpesp::Capabilities caps;
    return negotiate_locked(caps, &info);
}

esp_err_t detail::enable_push(TaskHandle_t task) {
    std::lock_guard lock(link_mutex);
    const auto err = board::wake::attach(task);
    push_mode = err == ESP_OK;
    return err;
}

void detail::disable_push() {
    std::lock_guard lock(link_mutex);
    push_mode = false;
    board::wake::detach();
    if (!board::peer_ready())
        board::wake::pulse_cs();
}

LinkStats link_stats() {
    std::lock_guard lock(link_mutex);
    return stats;
}

bool next_event(Event &event) {
    std::lock_guard lock(event_mutex);
    if (!count)
        return false;
    event = events[head];
    head = (head + 1) % events.size();
    --count;
    return true;
}

esp_err_t check_capabilities(const rpesp::Capabilities &caps) {
    rpesp::Capabilities expected;
    if (caps.version != expected.version || caps.schema != expected.schema)
        return ESP_ERR_INVALID_VERSION;
    expected.ready = caps.ready;
    return rpesp::encode(caps) == rpesp::encode(expected) ? ESP_OK : ESP_ERR_INVALID_RESPONSE;
}

esp_err_t negotiate(rpesp::Capabilities &caps) {
    Transaction transaction;
    return negotiate_locked(caps);
}

esp_err_t recover() {
    rpesp::Capabilities caps;
    return negotiate(caps);
}

esp_err_t read_status(EventStatus &status) {
    Byte data[5]{};
    const auto err = call(Op::events, {}, data);
    if (err == ESP_OK)
        status = {bool(data[0] & 1), bool(data[0] & 2), bool(data[0] & 4), rpesp::get32(data + 1)};
    return err;
}

bool send_event(const rpesp::Message &msg) {
    {
        std::lock_guard lock(event_mutex);
        if (!mailbox.send(msg, esp_random))
            return false;
    }
    detail::notify_outbox();
    return true;
}

bool next_event(rpesp::Message &msg) {
    std::lock_guard lock(event_mutex);
    return mailbox.next(msg);
}

unsigned pending_events() {
    std::lock_guard lock(event_mutex);
    return mailbox.pending();
}

esp_err_t poll_events() {
    Transaction transaction;
    static unsigned samples{};
    if (!stats.connected || samples >= 32) {
        rpesp::Capabilities caps;
        if (auto err = negotiate_locked(caps); err != ESP_OK)
            return err;
        samples = 0;
    }
    Byte data[5]{};
    auto err = exchange_locked(Op::events, {}, data);
    if (err != ESP_OK)
        return err;
    if (!stats.connected) {
        rpesp::Capabilities caps;
        if (auto e = negotiate_locked(caps); e != ESP_OK)
            return e;
    }
    ++samples;
    const auto changed = levels ^ data[0];
    if (changed & 1)
        emit(EventKind::ready, data[0] & 1);
    if (changed & 2)
        emit(EventKind::can_irq, bool(data[0] & 2));
    if (changed & 4)
        emit(EventKind::rs485_rx, bool(data[0] & 4));
    levels = data[0];
    stats.push_supported = (levels & wake_supported) != 0;
    const auto current = rpesp::get32(data + 1);
    if (flags != current)
        emit(EventKind::flags, current);
    flags = current;
    MailFrame outgoing{}, incoming{};
    {
        std::lock_guard queue_lock(event_mutex);
        if (!mailbox.pending() && !(levels & mail_pending))
            return ESP_OK;
        if (!(levels & mail_supported))
            return ESP_ERR_NOT_SUPPORTED;
        outgoing = mailbox.frame();
    }
    // Keep the link lock across both requests. Application queue access stays local.
    if (auto e = exchange_locked(Op::mail, outgoing, incoming); e != ESP_OK)
        return e;
    std::lock_guard queue_lock(event_mutex);
    return mailbox.accept(incoming) ? ESP_OK : ESP_ERR_INVALID_RESPONSE;
}

esp_err_t check_info(const Info &info) {
    if (info.version != rpesp::protocol_version)
        return ESP_ERR_INVALID_VERSION;
    if (info.relays != (cfg::relays ? rpesp::relay_channels : 0u) ||
        info.pwm != (cfg::pwm ? rpesp::pwm_channels : 0u) || info.i2c_buses != unsigned(cfg::rp_i2c))
        return ESP_ERR_INVALID_RESPONSE;
    return ESP_OK;
}

esp_err_t read_relay(unsigned channel, Output &state) {
    return read_output(Op::relay_get, channel, state);
}

esp_err_t read_pwm(unsigned channel, Output &state) { return read_output(Op::pwm_get, channel, state); }

esp_err_t write_relay(unsigned channel, bool high) {
    if (channel >= rpesp::relay_channels)
        return ESP_ERR_INVALID_ARG;
    const Byte args[]{static_cast<Byte>(channel), static_cast<Byte>(high)};
    return call(Op::relay_set, args, {});
}

esp_err_t write_pwm(unsigned channel, std::uint16_t duty) {
    if (channel >= rpesp::pwm_channels)
        return ESP_ERR_INVALID_ARG;
    const Byte args[]{static_cast<Byte>(channel), static_cast<Byte>(duty), static_cast<Byte>(duty >> 8)};
    return call(Op::pwm_set, args, {});
}

esp_err_t i2c(unsigned bus, unsigned address, std::span<const Byte> tx, std::span<Byte> rx) {
    if (bus != 1 || address < 8 || address > 0x77 || tx.size() > max_i2c || rx.size() > max_i2c ||
        (tx.empty() && rx.empty()))
        return ESP_ERR_INVALID_ARG;
    std::array<Byte, 3 + max_i2c> args{static_cast<Byte>(bus), static_cast<Byte>(address),
                                       static_cast<Byte>(rx.size())};
    std::copy(tx.begin(), tx.end(), args.begin() + 3);
    return call(Op::i2c, std::span(args).first(3 + tx.size()), rx);
}
} // namespace rp

namespace rp {
esp_err_t gpio(unsigned pin, PinMode mode, bool &sample) {
    if (pin > 47)
        return ESP_ERR_INVALID_ARG;
    Byte args[]{Byte(pin), Byte(mode)}, out[1]{};
    auto err = call(Op::pin, args, out);
    if (err == ESP_OK && mode == PinMode::read)
        sample = out[0];
    return err;
}

esp_err_t spi(unsigned slot, std::span<const Byte> tx, std::span<Byte> rx) {
    if (slot >= 5 || tx.empty() || tx.size() > 32 || tx.size() != rx.size())
        return ESP_ERR_INVALID_ARG;
    std::array<Byte, 33> args{Byte(slot)};
    std::copy(tx.begin(), tx.end(), args.begin() + 1);
    return call(Op::spi, std::span(args).first(tx.size() + 1), rx);
}

esp_err_t spi(unsigned slot, std::span<const Byte> tx, std::span<Byte> rx, rpesp::SpiSettings settings) {
    if (slot >= 4 || !settings.valid() || tx.empty() || tx.size() > 32 || tx.size() != rx.size())
        return ESP_ERR_INVALID_ARG;
    std::array<Byte, 35> args{Byte(slot | settings.mode << 2), Byte(settings.khz),
                              Byte(settings.khz >> 8)};
    std::copy(tx.begin(), tx.end(), args.begin() + 3);
    return call(Op::spi_device, std::span(args).first(tx.size() + 3), rx);
}

esp_err_t can_pending(bool &pending) {
    Byte out[1]{};
    auto err = call(Op::irq, {}, out);
    if (err == ESP_OK)
        pending = out[0];
    return err;
}

esp_err_t rs485_write(std::span<const Byte> bytes) {
    if (bytes.empty() || bytes.size() > 32)
        return ESP_ERR_INVALID_ARG;
    return call(Op::serial_tx, bytes, {});
}

esp_err_t rs485_read(std::span<Byte> bytes, std::size_t &count) {
    count = 0;
    if (bytes.empty() || bytes.size() > 32)
        return ESP_ERR_INVALID_ARG;
    Byte args[]{Byte(bytes.size())};
    std::array<Byte, 33> out{};
    auto err = call(Op::serial_rx, args, std::span(out).first(bytes.size() + 1));
    if (err != ESP_OK)
        return err;
    if (out[0] > bytes.size())
        return ESP_ERR_INVALID_RESPONSE;
    count = out[0];
    std::copy_n(out.begin() + 1, count, bytes.begin());
    return ESP_OK;
}
} // namespace rp
