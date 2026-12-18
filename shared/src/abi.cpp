#include "rpesp.hpp"
#include "rpesp/bsp.h"
#include "rpesp/capabilities.hpp"
#include <algorithm>
#include <span>
#ifdef RPESP_ABI_RP
#include "pico/error.h"
#endif

static_assert(sizeof(rpesp_message) == 28 && sizeof(rpesp_capabilities) == 40);
static_assert(sizeof(rpesp_event) == 12 && sizeof(rpesp_stats) == 32);
static_assert(rpesp::Message{}.payload.size() == RPESP_PAYLOAD_SIZE &&
              rpesp::event_capacity == RPESP_QUEUE_DEPTH);
static_assert(rp_wire::max_i2c == RPESP_TRANSFER_LIMIT);

namespace {
#ifdef RPESP_ABI_RP
constexpr uint32_t platform = RPESP_RP2350;
#else
constexpr uint32_t platform = RPESP_ESP32C5;

rpesp_result status(esp_err_t err) {
    switch (err) {
    case ESP_OK:
        return RPESP_OK;
    case ESP_ERR_INVALID_ARG:
        return RPESP_INVALID;
    case ESP_ERR_INVALID_STATE:
        return RPESP_STATE;
    case ESP_ERR_TIMEOUT:
        return RPESP_TIMEOUT;
    case ESP_ERR_NOT_SUPPORTED:
        return RPESP_UNSUPPORTED;
    case ESP_ERR_INVALID_VERSION:
        return RPESP_INCOMPATIBLE;
    case ESP_ERR_INVALID_RESPONSE:
        return RPESP_BAD_RESPONSE;
    case ESP_ERR_NO_MEM:
        return RPESP_NO_MEMORY;
    default:
        return RPESP_IO;
    }
}
#endif
} // namespace

uint32_t rpesp_abi_version() { return RPESP_ABI_VERSION; }

uint32_t rpesp_platform() { return platform; }

rpesp_result rpesp_init() {
#ifdef RPESP_ABI_RP
    rpesp::init();
    return RPESP_OK;
#else
    return status(rpesp::init());
#endif
}

rpesp_result rpesp_init_peripherals() {
#ifdef RPESP_ABI_RP
    rpesp::init_peripherals();
    return RPESP_OK;
#else
    return status(board::init_i2c());
#endif
}

rpesp_result rpesp_poll() {
#ifdef RPESP_ABI_RP
    rpesp::poll();
    return RPESP_OK;
#else
    return status(rpesp::poll());
#endif
}

rpesp_result rpesp_send(const rpesp_message *m) {
    if (!m || m->size > RPESP_PAYLOAD_SIZE)
        return RPESP_INVALID;
    rpesp::Message msg{m->type, m->value, m->size, {}};
    std::copy_n(m->payload, m->size, msg.payload.begin());
    return rpesp::send_event(msg) ? RPESP_OK : RPESP_FULL;
}

rpesp_result rpesp_receive(rpesp_message *m) {
    if (!m)
        return RPESP_INVALID;
    rpesp::Message msg;
    if (!rpesp::next_event(msg))
        return RPESP_EMPTY;
    *m = {msg.value, msg.type, msg.size, {}, 0};
    std::copy_n(msg.payload.begin(), msg.size, m->payload);
    return RPESP_OK;
}

uint32_t rpesp_pending() { return rpesp::pending_events(); }

rpesp_result rpesp_get_capabilities(rpesp_capabilities *out) {
    if (!out)
        return RPESP_INVALID;
    rpesp::Capabilities c;
#ifdef RPESP_ABI_RP
    c.ready = board::peripherals_ready();
#else
    if (auto e = rp::negotiate(c); e != ESP_OK)
        return status(e);
#endif
    const auto &o = c.options;
    const auto raw = rpesp::encode(c);
    *out = {o.link_hz,
            o.spi_hz,
            o.baud,
            o.i2c_hz,
            o.shunt_microohms,
            uint16_t(raw[4] | ((raw[5] & 15) << 8)),
            uint16_t(o.can_kbps),
            c.schema,
            c.version,
            c.max_transfer,
            c.spi_slots,
            uint8_t(c.ready),
            uint8_t(o.parity),
            uint8_t(o.stop_bits),
            {},
            uint8_t(o.can_cs),
            uint8_t(o.can_irq),
            uint8_t(o.rs485_dir),
            {}};
    std::copy(o.hub_cs.begin(), o.hub_cs.end(), out->hub_cs);
    return RPESP_OK;
}

#ifdef RPESP_ABI_RP
rpesp_result rpesp_set_flags(uint32_t flags) {
    board::set_event_flags(flags);
    return RPESP_OK;
}

rpesp_result rpesp_recover() { return RPESP_UNSUPPORTED; }

rpesp_result rpesp_get_stats(rpesp_stats *) { return RPESP_UNSUPPORTED; }

rpesp_result rpesp_next_event(rpesp_event *) { return RPESP_UNSUPPORTED; }

rpesp_result rpesp_start_events(uint32_t, uint8_t) { return RPESP_UNSUPPORTED; }

rpesp_result rpesp_stop_events() { return RPESP_UNSUPPORTED; }

rpesp_result rpesp_events_running(uint8_t *) { return RPESP_UNSUPPORTED; }
#else
rpesp_result rpesp_set_flags(uint32_t) { return RPESP_UNSUPPORTED; }

rpesp_result rpesp_recover() { return status(rp::recover()); }

rpesp_result rpesp_get_stats(rpesp_stats *out) {
    if (!out)
        return RPESP_INVALID;
    auto s = rp::link_stats();
    *out = {s.requests,
            s.faults,
            s.retries,
            s.recoveries,
            s.dropped_events,
            s.wake_errors,
            status(s.last_error),
            uint8_t(s.connected),
            uint8_t(s.push_supported),
            {}};
    return RPESP_OK;
}

rpesp_result rpesp_next_event(rpesp_event *out) {
    if (!out)
        return RPESP_INVALID;
    rp::Event e;
    if (!rp::next_event(e))
        return RPESP_EMPTY;
    *out = {e.value, status(e.error), uint32_t(e.kind)};
    return RPESP_OK;
}

rpesp_result rpesp_start_events(uint32_t ms, uint8_t push) {
    if (push > 1)
        return RPESP_INVALID;
    return status(push ? rp::start_push(ms) : rp::start_events(ms));
}

rpesp_result rpesp_stop_events() {
    rp::stop_events();
    return RPESP_OK;
}

rpesp_result rpesp_events_running(uint8_t *running) {
    if (!running)
        return RPESP_INVALID;
    *running = rp::events_running();
    return RPESP_OK;
}
#endif

rpesp_result rpesp_gpio(uint8_t pin, uint8_t mode, uint8_t *out) {
    if (!out || pin > 47 || mode > RPESP_GPIO_HIGH)
        return RPESP_INVALID;
    bool sample = false;
#ifdef RPESP_ABI_RP
    bool ok = mode == RPESP_GPIO_READ    ? board::gpio_read(pin, sample)
              : mode == RPESP_GPIO_INPUT ? board::gpio_input(pin)
                                         : board::gpio_output(pin, mode == RPESP_GPIO_HIGH);
    if (!ok)
        return RPESP_UNSUPPORTED;
#else
    auto e = rp::gpio(pin, static_cast<rp::PinMode>(mode), sample);
    if (e != ESP_OK)
        return status(e);
#endif
    *out = sample;
    return RPESP_OK;
}

rpesp_result rpesp_relay(uint8_t channel, uint8_t high) {
    if (channel >= 8 || high > 1)
        return RPESP_INVALID;
#ifdef RPESP_ABI_RP
    return board::relay_level(channel, high) ? RPESP_OK : RPESP_UNSUPPORTED;
#else
    return status(rp::write_relay(channel, high));
#endif
}

rpesp_result rpesp_pwm(uint8_t channel, uint16_t duty) {
    if (channel >= 4)
        return RPESP_INVALID;
#ifdef RPESP_ABI_RP
    return board::pwm_level(channel, duty) ? RPESP_OK : RPESP_UNSUPPORTED;
#else
    return status(rp::write_pwm(channel, duty));
#endif
}

rpesp_result rpesp_spi(uint8_t slot, uint8_t mode, uint16_t khz, const uint8_t *tx, uint8_t *rx,
                       size_t n) {
    if (!tx || !rx || !n || n > RPESP_TRANSFER_LIMIT || mode > 3 || slot > 4 ||
        (slot == 4 && (mode || khz)))
        return RPESP_INVALID;
    std::span<const uint8_t> a(tx, n);
    std::span<uint8_t> b(rx, n);
#ifdef RPESP_ABI_RP
    if (!(slot == 4 ? cfg::can : cfg::spi_hub))
        return RPESP_UNSUPPORTED;
    if (!board::peripherals_ready())
        return RPESP_STATE;
    bool ok = slot == 4 ? board::expansion_exchange(slot, a, b)
                        : board::expansion_exchange(slot, a, b, {mode, khz});
    return ok ? RPESP_OK : RPESP_IO;
#else
    return status(slot == 4 ? rp::spi(slot, a, b) : rp::spi(slot, a, b, {mode, khz}));
#endif
}

rpesp_result rpesp_i2c(uint8_t address, const uint8_t *tx, size_t nt, uint8_t *rx, size_t nr) {
    if ((!nt && !nr) || (!tx && nt) || (!rx && nr) || nt > RPESP_TRANSFER_LIMIT ||
        nr > RPESP_TRANSFER_LIMIT || address < 8 || address > 0x77)
        return RPESP_INVALID;
    std::span<const uint8_t> a(tx, nt);
    std::span<uint8_t> b(rx, nr);
#ifdef RPESP_ABI_RP
    if (!cfg::rp_i2c)
        return RPESP_UNSUPPORTED;
    if (!board::peripherals_ready())
        return RPESP_STATE;
    constexpr auto bus = board::I2c::bus1;
    int result = !nt   ? board::i2c_read(bus, address, b)
                 : !nr ? board::i2c_write(bus, address, a)
                       : board::i2c_write_read(bus, address, a, b);
    if (result == PICO_ERROR_TIMEOUT)
        return RPESP_TIMEOUT;
    return result == int(nr ? nr : nt) ? RPESP_OK : RPESP_IO;
#else
    return status(rp::i2c(1, address, a, b));
#endif
}

rpesp_result rpesp_rs485_write(const uint8_t *data, size_t n) {
    if (!data || !n || n > RPESP_TRANSFER_LIMIT)
        return RPESP_INVALID;
#ifdef RPESP_ABI_RP
    if (!cfg::rs485)
        return RPESP_UNSUPPORTED;
    if (!board::peripherals_ready())
        return RPESP_STATE;
    board::rs485_write({data, n});
    return RPESP_OK;
#else
    return status(rp::rs485_write({data, n}));
#endif
}

rpesp_result rpesp_rs485_read(uint8_t *data, size_t n, size_t *count) {
    if (!data || !count || !n || n > RPESP_TRANSFER_LIMIT)
        return RPESP_INVALID;
#ifdef RPESP_ABI_RP
    if (!cfg::rs485)
        return RPESP_UNSUPPORTED;
    if (!board::peripherals_ready())
        return RPESP_STATE;
    *count = board::rs485_read({data, n});
    return RPESP_OK;
#else
    return status(rp::rs485_read({data, n}, *count));
#endif
}

namespace {
auto can_controller() {
#ifdef RPESP_ABI_RP
    return board::can_controller();
#else
    return rp::can_controller();
#endif
}

rpesp_result can_status(rpesp::CanResult result) {
    using R = rpesp::CanResult;
    switch (result) {
    case R::ok:
        return RPESP_OK;
    case R::empty:
        return RPESP_EMPTY;
    case R::busy:
        return RPESP_FULL;
    case R::invalid:
        return RPESP_INVALID;
    case R::mode_error:
        return RPESP_STATE;
    default:
        return RPESP_IO;
    }
}
} // namespace

rpesp_result rpesp_can_begin(uint16_t kbps, uint8_t listen_only) {
    if (listen_only > 1)
        return RPESP_INVALID;
    if (!cfg::can)
        return RPESP_UNSUPPORTED;
    return can_status(can_controller().begin(kbps, listen_only));
}

rpesp_result rpesp_can_send(const rpesp_frame *f) {
    if (!f || f->length > 8 || f->extended > 1 || f->remote > 1)
        return RPESP_INVALID;
    if (!cfg::can)
        return RPESP_UNSUPPORTED;
    rpesp::Frame frame{f->id, bool(f->extended), bool(f->remote), f->length, {}};
    if (!frame.remote)
        std::copy_n(f->data, f->length, frame.data.begin());
    return can_status(can_controller().send(frame));
}

rpesp_result rpesp_can_receive(rpesp_frame *out) {
    if (!out)
        return RPESP_INVALID;
    if (!cfg::can)
        return RPESP_UNSUPPORTED;
    rpesp::Frame f;
    auto result = can_status(can_controller().receive(f));
    if (result != RPESP_OK)
        return result;
    *out = {f.id, uint8_t(f.extended), uint8_t(f.remote), f.length, {}, 0};
    std::copy_n(f.data.begin(), f.length, out->data);
    return RPESP_OK;
}

#ifdef RPESP_ABI_RP
rpesp_result rpesp_read_status(rpesp_levels *) { return RPESP_UNSUPPORTED; }

rpesp_result rpesp_read_power(rpesp_power *) { return RPESP_UNSUPPORTED; }

rpesp_result rpesp_local_i2c(uint8_t, const uint8_t *, size_t, uint8_t *, size_t) {
    return RPESP_UNSUPPORTED;
}
#else
rpesp_result rpesp_read_status(rpesp_levels *out) {
    if (!out)
        return RPESP_INVALID;
    rp::EventStatus s;
    auto err = rp::read_status(s);
    if (err == ESP_OK)
        *out = {s.flags, uint8_t(s.ready), uint8_t(s.can_irq), uint8_t(s.rs485_rx), 0};
    return status(err);
}

rpesp_result rpesp_read_power(rpesp_power *out) {
    if (!out)
        return RPESP_INVALID;
    board::Power p;
    auto err = board::read_power(p);
    if (err == ESP_OK)
        *out = {p.volts, p.amps, p.watts};
    return status(err);
}

rpesp_result rpesp_local_i2c(uint8_t address, const uint8_t *tx, size_t nt, uint8_t *rx, size_t nr) {
    if ((!nt && !nr) || (!tx && nt) || (!rx && nr) || nt > RPESP_TRANSFER_LIMIT ||
        nr > RPESP_TRANSFER_LIMIT || address < 8 || address > 0x77)
        return RPESP_INVALID;
    return status(board::local_i2c(address, {tx, nt}, {rx, nr}));
}
#endif
