#include "detail/wake.hpp"
#include "esp_timer.h"
#include "rp.hpp"
#include "rp2350/include/board.hpp"
#include "rpesp.hpp"
#include "rpesp/bsp.h"
#include "rpesp/config/settings.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>

namespace board {
static bool ready, incoming, disconnected, timeout_after_commit, corrupt_crc, bad_config;
static unsigned relay_writes{}, serial_reads{};
static bool corrupt_mail{};
static rp_wire::Packet response;
static unsigned links{}, i2c_inits{};
static esp_err_t link_error = ESP_OK;

esp_err_t init_link() {
    ++links;
    return link_error;
}

esp_err_t init_i2c() {
    ++i2c_inits;
    return ESP_OK;
}

esp_err_t local_i2c(unsigned address, Bytes tx, Buffer rx) {
    assert(address == 0x40);
    if (rx.empty()) {
        assert(tx.size() == 2 && tx[0] == 7 && tx[1] == 9);
        return ESP_OK;
    }
    assert(tx.size() == 1 && rx.size() == 2);
    if (tx[0] == 1) {
        rx[0] = 0xff;
        rx[1] = 0xfe;
    } else {
        assert(tx[0] == 2);
        rx[0] = 0x03;
        rx[1] = 0x20;
    }
    return ESP_OK;
}

static bool selected{}, armed{};
static unsigned interrupts{}, pulses{};

bool link_selected() { return selected; }

namespace wake {
esp_err_t attach(TaskHandle_t) { return ESP_OK; }

void detach() { armed = false; }

void mask() { armed = false; }

esp_err_t arm() {
    armed = true;
    if (peer_ready())
        xTaskNotifyGive(scheduled);
    return ESP_OK;
}

void pulse_cs() {
    ++pulses;
    selected = true;
    poll();
    selected = false;
    poll();
}
} // namespace wake

static uint8_t tx, rx;

bool queue_reply(uint8_t value) {
    if (selected)
        return false;
    tx = value;
    ready = true;
    if (armed) {
        ++interrupts;
        xTaskNotifyGive(scheduled);
    }
    return true;
}

bool take_request(uint8_t &value) {
    if (!incoming)
        return false;
    value = rx;
    incoming = false;
    return true;
}

bool peer_ready() {
    poll();
    return ready && !disconnected;
}

esp_err_t exchange(uint8_t request, uint8_t &reply) {
    reply = tx;
    ready = false;
    rx = request;
    incoming = true;
    poll();
    if (request == rp_wire::commit) {
        response.size = 0;
        if (timeout_after_commit) {
            timeout_after_commit = false;
            return ESP_ERR_TIMEOUT;
        }
    }
    if (request == rp_wire::clock_reply) {
        auto i = response.size++;
        if (bad_config && response.bytes[1] == uint8_t(rp_wire::Op::capabilities) && i == 14)
            reply ^= 1; // change spi_hz with a valid CRC
        response.bytes[i] = reply;
        if (i >= 4 && i == 4u + response.bytes[3]) {
            if (bad_config)
                reply = response.crc();
            if (corrupt_mail && response.bytes[1] == uint8_t(rp_wire::Op::mail)) {
                corrupt_mail = false;
                reply ^= 1;
            }
            if (corrupt_crc) {
                corrupt_crc = false;
                reply ^= 1;
            }
        }
    }
    return ESP_OK;
}

bool peripherals_ready() { return true; }

bool expansion_irq() { return true; }

bool rs485_pending() { return true; }

bool expansion_exchange(unsigned, Bytes x, Buffer y) {
    std::copy(x.begin(), x.end(), y.begin());
    return true;
}

bool expansion_exchange(unsigned slot, Bytes tx, Buffer rx, rpesp::SpiSettings settings) {
    assert(slot == 2 && settings.mode == 3 && settings.khz == 1250);
    return expansion_exchange(slot, tx, rx);
}

int i2c_write(I2c, uint8_t, Bytes x) { return x.size(); }

int i2c_read(I2c, uint8_t, Buffer y) { return y.size(); }

int i2c_write_read(I2c, uint8_t, Bytes x, Buffer y) {
    y.front() = x.front();
    return y.size();
}

void rs485_write(Bytes) {}

size_t rs485_read(Buffer y) {
    ++serial_reads;
    y.front() = 123;
    return 1;
}

bool relay_level(unsigned, bool) {
    ++relay_writes;
    return true;
}

bool pwm_level(unsigned, uint16_t) { return true; }

bool gpio_input(unsigned) { return true; }

bool gpio_output(unsigned, bool) { return true; }

bool gpio_read(unsigned, bool &b) {
    b = true;
    return true;
}
} // namespace board

static void test_push() {
    assert(rp::start_push(0) == ESP_ERR_INVALID_ARG);
    assert(rpesp_start_events(2000, 1) == RPESP_OK);
    assert(rp::start_events() == ESP_ERR_INVALID_STATE);
    static unsigned phase{};
    on_wait = [] {
        assert(board::armed && rp::link_stats().push_supported);
        if (phase == 0) {
            assert(!board::peer_ready() && !notified);
            const auto before = board::pulses;
            rp::Info info{};
            assert(rp::read_info(info) == ESP_OK && board::pulses > before);
            assert(!board::peer_ready() && !notified);
            // Only RP code runs until the READY edge, without an ESP poll.
            assert(board::send_event({.type = 3, .value = 987}));
            board::poll();
            assert(notified && board::interrupts == 1);
        } else if (phase == 1) {
            rpesp::Message sample;
            assert(rpesp::next_event(sample) && sample.type == 3 && sample.value == 987);
            assert(!rpesp::next_event(sample));
            assert(notified && board::pending_events() == 1);
        } else {
            assert(phase == 2 && !board::pending_events() && !notified);
            assert(!board::peer_ready() && board::interrupts == 2);
            rp::stop_events();
        }
        ++phase;
    };
    scheduled(nullptr);
    on_wait = nullptr;
    assert(phase == 3 && !rp::events_running() && !board::armed);
    assert(!rp::link_stats().wake_errors && rp::poll_events() == ESP_OK);
    puts("PASS: RP READY interrupt, ESP wake from idle, immediate fetch and ACK, clean stop");
}

static void test_mail() {
    using rpesp::Message;
    Message a{.type = 0xabcd, .value = 0xf1234567, .size = 20}, b{};
    for (unsigned i = 0; i < a.size; ++i)
        a.payload[i] = uint8_t(255 - i);
    assert(!rpesp::next_event(b) && !board::next_event(b));
    assert(!rpesp::send_event({.size = 21}) && !board::send_event({.size = 21}));
    assert(rpesp::send_event(a) && board::send_event({.type = 2, .value = 42}));
    board::corrupt_mail = true;
    assert(rpesp::poll() == ESP_ERR_INVALID_RESPONSE);
    assert(board::next_event(b) && b.value == a.value && b.type == a.type && b.size == 20 &&
           b.payload == a.payload);
    assert(!rpesp::next_event(b) && rpesp::pending_events() == 1 && board::pending_events() == 1);
    assert(rpesp::poll() == ESP_OK && !board::next_event(b));
    assert(rpesp::next_event(b) && b.type == 2 && b.value == 42);
    assert(!rpesp::pending_events() && board::pending_events() == 1);
    assert(rpesp::poll() == ESP_OK && !board::pending_events() && !rpesp::next_event(b));

    // Fill both local outboxes, then both receive queues. Repeated values are distinct.
    for (unsigned i = 0; i < rpesp::event_capacity; ++i) {
        assert(board::send_event({.type = 5, .value = i / 2}));
        assert(rpesp::send_event({.type = 6, .value = i}));
    }
    assert(!board::send_event(a) && !rpesp::send_event(a));
    rpesp_message full{};
    assert(rpesp_send(&full) == RPESP_FULL);
    for (unsigned i = 0; i <= rpesp::event_capacity; ++i)
        assert(rpesp::poll() == ESP_OK);
    assert(!board::pending_events() && !rpesp::pending_events());
    assert(board::send_event({.value = 55}) && rpesp::send_event({.value = 66}));
    assert(rpesp::poll() == ESP_OK && rpesp::poll() == ESP_OK);
    assert(board::pending_events() == 1 && rpesp::pending_events() == 1);
    for (unsigned i = 0; i < rpesp::event_capacity; ++i) {
        assert(rpesp::next_event(b) && b.type == 5 && b.value == i / 2);
        assert(board::next_event(b) && b.type == 6 && b.value == i);
    }
    assert(rpesp::poll() == ESP_OK && rpesp::poll() == ESP_OK);
    assert(rpesp::next_event(b) && b.value == 55 && !rpesp::next_event(b));
    assert(board::next_event(b) && b.value == 66 && !board::next_event(b));
    assert(!board::pending_events() && !rpesp::pending_events());
    // A passive C5 can still receive a message posted by the RP.
    assert(board::send_event({.type = 100, .value = 77}));
    assert(!rpesp::pending_events() && rpesp::poll() == ESP_OK);
    assert(rpesp::next_event(b) && b.type == 100 && b.value == 77);
    assert(rpesp::poll() == ESP_OK && !board::pending_events());

    // Run the same ping/pong path as the examples without starting a worker.
    assert(rpesp::send_event({.type = 1, .value = 123}));
    assert(rpesp::poll() == ESP_OK && board::next_event(b) && b.type == 1);
    b.type = 2;
    assert(board::send_event(b));
    assert(rpesp::poll() == ESP_OK && rpesp::next_event(b) && b.type == 2 && b.value == 123);
    assert(rpesp::poll() == ESP_OK && !board::pending_events());
    puts("PASS: bidirectional event FIFO, full queues, ID wrap, lost ACK, RP-only send and ping/pong");
}

static void test_link() {
    rpesp::Capabilities caps;
    assert(rp::negotiate(caps) == ESP_OK && caps.ready);
    assert(caps.options.baud == cfg::baud && caps.options.hub_cs == cfg::active.hub_cs);
    auto serial_caps = caps;
    serial_caps.options.parity = cfg::Parity::odd;
    serial_caps.options.stop_bits = 2;
    auto decoded = rpesp::decode(rpesp::encode(serial_caps));
    assert(decoded.options.parity == cfg::Parity::odd && decoded.options.stop_bits == 2);
    auto mismatch = caps;
    ++mismatch.schema;
    assert(rp::check_capabilities(mismatch) == ESP_ERR_INVALID_VERSION);
    mismatch = caps;
    ++mismatch.options.rs485_dir;
    assert(rp::check_capabilities(mismatch) == ESP_ERR_INVALID_RESPONSE);
    board::bad_config = true;
    assert(rp::negotiate(caps) == ESP_ERR_INVALID_RESPONSE);
    assert(caps.options.spi_hz != cfg::spi_hz && !rp::link_stats().connected);
    const auto writes = board::relay_writes;
    if (cfg::relays)
        assert(rp::write_relay(0, true) == ESP_ERR_INVALID_RESPONSE && board::relay_writes == writes);
    board::bad_config = false;
    assert(rp::recover() == ESP_OK);
    const auto stats = rp::link_stats();
    board::corrupt_crc = true;
    assert(rp::recover() == ESP_OK && rp::link_stats().retries == stats.retries + 1);
    board::disconnected = true;
    mock_tick_us = 100000;
    assert(rpesp_recover() == RPESP_TIMEOUT && !rp::link_stats().connected);
    assert(rp::link_stats().retries == stats.retries + 2);
    mock_tick_us = 1;
    board::disconnected = false;
    assert(rp::poll_events() == ESP_OK && rp::link_stats().connected);
    if (cfg::relays) {
        board::timeout_after_commit = true;
        assert(rp::write_relay(0, true) == ESP_ERR_TIMEOUT);
        assert(board::relay_writes == writes + 1 && !rp::link_stats().connected);
        rp::Output last{};
        assert(rp::read_relay(0, last) == ESP_OK && last.level == 1);
        assert(board::relay_writes == writes + 1 && rp::link_stats().connected);
    }
    if (cfg::rs485) {
        auto before = board::serial_reads;
        board::corrupt_crc = true;
        uint8_t data[2]{};
        size_t n{};
        assert(rp::rs485_read(data, n) == ESP_ERR_INVALID_RESPONSE && n == 0);
        assert(board::serial_reads == before + 1);
        assert(rp::recover() == ESP_OK);
    }
    rp::Event event;
    bool lost = false, online = false, rejected = false;
    rpesp_event link_event{};
    while (rpesp_next_event(&link_event) == RPESP_OK) {
        lost |= link_event.kind == RPESP_DISCONNECTED;
        online |= link_event.kind == RPESP_CONNECTED;
        rejected |= link_event.kind == RPESP_INCOMPATIBLE_PEER;
    }
    assert(lost && online && rejected);
    const auto before = board::serial_reads;
    board::set_event_flags(42);
    rp::EventStatus status{};
    assert(rp::read_status(status) == ESP_OK && status.flags == 42 && status.ready);
    assert(status.can_irq == cfg::can && status.rs485_rx == cfg::rs485);
    assert(rp::poll_events() == ESP_OK && board::serial_reads == before);
    bool found = false;
    while (rp::next_event(event))
        found |= event.kind == rp::EventKind::flags && event.value == 42;
    assert(found && rp::poll_events() == ESP_OK && !rp::next_event(event));
    auto dropped = rp::link_stats().dropped_events;
    for (unsigned i = 1; i <= 20; ++i) {
        board::set_event_flags(i);
        assert(rp::poll_events() == ESP_OK);
    }
    assert(rp::link_stats().dropped_events == dropped + 4);
    for (unsigned i = 5; i <= 20; ++i)
        assert(rp::next_event(event) && event.kind == rp::EventKind::flags && event.value == i);
    assert(!rp::next_event(event));
    assert(rp::start_events(0) == ESP_ERR_INVALID_ARG);
    assert(rp::start_events() == ESP_OK && rp::events_running());
    assert(rp::start_events() == ESP_ERR_INVALID_STATE);
    board::set_event_flags(100);
    rp::stop_events();
    scheduled(nullptr);
    assert(!rp::events_running() && rp::next_event(event) && event.value == 100);
    puts("PASS: negotiation, CRC, offline recovery, no replay, async events and overflow");
}

extern "C" void test_abi();
extern "C" void test_reply();

#ifdef RPESP_TEST_RUST
extern "C" int32_t rust_roundtrip();

extern "C" void mock_reply() {
    rpesp::Message m;
    assert(board::next_event(m) && m.type == 100);
    ++m.type;
    assert(board::send_event(m));
}
#endif

int main(int argc, char **) {
#ifdef RPESP_TEST_RUST
    if (argc == 2)
        return rust_roundtrip();
#else
    (void)argc;
#endif
    static_assert(!board::valid_pin(static_cast<board::ExpansionPin>(64)));
    static_assert(board::valid_pin(board::ExpansionPin::io23));
    board::link_error = ESP_FAIL;
    assert(rpesp::init() == ESP_FAIL && board::i2c_inits == 0);
    board::link_error = ESP_OK;
    assert(rpesp::init() == ESP_OK && board::links == 2);
    assert(board::i2c_inits == unsigned(cfg::esp_i2c && cfg::auto_init));

    constexpr rpesp::I2cDevice local(rpesp::I2cBus::local, 0x40);
    constexpr rpesp::I2cDevice remote(rpesp::I2cBus::remote, 0x40);
    constexpr rpesp::I2cDevice invalid(rpesp::I2cBus::local, 0x140);
    assert(invalid.write_register(7, 9) == ESP_ERR_INVALID_ARG);
    assert(local.read_register(1, {}) == ESP_ERR_INVALID_ARG);
    assert(local.write_register(7, 9) == ESP_OK);
    uint8_t oversize[33]{};
    assert(remote.read_register(1, oversize) == ESP_ERR_INVALID_ARG);
    board::Power power{};
    if (cfg::ina226) {
        assert(board::read_power(power, 5000) == ESP_OK);
        assert(power.amps == -0.001 && power.volts == 1.0 && power.watts == -0.001);
        assert(board::read_power(power, 0) == ESP_ERR_INVALID_ARG);
    } else {
        assert(board::read_power(power) == ESP_ERR_NOT_SUPPORTED);
    }
    rp::Info info{};
    assert(rp::probe(info) == ESP_OK);
    auto bad = info;
    ++bad.version;
    assert(rp::check_info(bad) == ESP_ERR_INVALID_VERSION);
    bad = info;
    ++bad.i2c_buses;
    assert(rp::check_info(bad) == ESP_ERR_INVALID_RESPONSE);
    assert(rp::read_info(info) == ESP_OK && info.version == 2);
    auto expected = [](bool on) { return on ? ESP_OK : ESP_ERR_NOT_SUPPORTED; };
    assert(info.relays == (cfg::relays ? 8 : 0));
    assert(rp::write_relay(7, true) == expected(cfg::relays));
    assert(rp::write_relay(8, true) == ESP_ERR_INVALID_ARG);
    assert(rp::write_pwm(3, 65535) == expected(cfg::pwm));
    rp::Output o{};
    if (cfg::pwm)
        assert(rp::read_pwm(3, o) == ESP_OK && o.level == 65535 && o.configured);
    uint8_t x[32]{42}, y[32]{};
    assert(remote.read_register(12, y) == expected(cfg::rp_i2c));
    if (cfg::rp_i2c)
        assert(y[0] == 12);
    assert(remote.write_register(3, 4) == expected(cfg::rp_i2c));
    for (unsigned i = 0; i < 5; i++)
        assert(rp::spi(i, x, y) == expected(i == 4 ? cfg::can : cfg::spi_hub));
    assert(rp::spi(5, x, y) == ESP_ERR_INVALID_ARG);
    const auto chip = rp::spi_device(2, {3, 1250});
    assert(chip.write_read(x, y) == ESP_ERR_INVALID_ARG);
    assert(chip.write_read(std::span(x).first(1), std::span(y).first(31), 0xa3) ==
           expected(cfg::spi_hub));
    if (cfg::spi_hub)
        assert(y[30] == 0xa3);
    assert(rp::spi_device(4).transfer(x, y) == ESP_ERR_INVALID_ARG);
    assert(rp::spi_device(1, {4, 0}).transfer(x, y) == ESP_ERR_INVALID_ARG);
    assert(rp::i2c(1, 0x40, x, y) == expected(cfg::rp_i2c));
    if (cfg::rp_i2c)
        assert(y[0] == 42);
    bool high{};
    assert(rp::gpio(44, rp::PinMode::read, high) == expected(cfg::gpio));
    assert(rp::can_pending(high) == expected(cfg::can));
    size_t n{};
    assert(rp::rs485_write(x) == expected(cfg::rs485));
    assert(rp::rs485_read(y, n) == expected(cfg::rs485));
    if (cfg::rs485)
        assert(n == 1 && y[0] == 123);
    for (int i = 0; i < 260; i++)
        assert(rp::read_info(info) == ESP_OK);
    test_link();
    test_mail();
    test_push();
    test_abi();
    rpesp::Message msg;
    assert(board::next_event(msg) && msg.type == 77);
    ++msg.type;
    assert(board::send_event(msg));
    test_reply();
    puts("PASS: C5 client -> RP poll -> C5 response, feature flags and sequence wrap");
}
