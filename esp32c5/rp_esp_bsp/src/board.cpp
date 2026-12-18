#include "board.hpp"
#include "detail/wake.hpp"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_attr.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "rpesp/config/settings.hpp"

namespace board {
namespace {
spi_device_handle_t peer{};
constexpr auto irq = GPIO_NUM_6;
constexpr auto cs = GPIO_NUM_1;
} // namespace

esp_err_t configure_input(ExpansionPin pin) {
    if (!cfg::gpio)
        return ESP_ERR_NOT_SUPPORTED;
    if (!valid_pin(pin))
        return ESP_ERR_INVALID_ARG;
    gpio_config_t config{};
    config.pin_bit_mask = 1ULL << static_cast<unsigned>(pin);
    config.mode = GPIO_MODE_INPUT;
    return gpio_config(&config);
}

esp_err_t configure_output(ExpansionPin pin, bool initial_high) {
    auto err = write(pin, initial_high);
    if (err != ESP_OK)
        return err;
    gpio_config_t config{};
    config.pin_bit_mask = 1ULL << static_cast<unsigned>(pin);
    config.mode = GPIO_MODE_INPUT_OUTPUT;
    return gpio_config(&config);
}

bool read(ExpansionPin pin) {
    return cfg::gpio && valid_pin(pin) && gpio_get_level(static_cast<gpio_num_t>(pin));
}

esp_err_t write(ExpansionPin pin, bool high) {
    if (!cfg::gpio)
        return ESP_ERR_NOT_SUPPORTED;
    if (!valid_pin(pin))
        return ESP_ERR_INVALID_ARG;
    return gpio_set_level(static_cast<gpio_num_t>(pin), high);
}

esp_err_t init_link() {
    if (peer)
        return ESP_OK;
    auto pin_err = gpio_set_level(cs, 1);
    if (pin_err != ESP_OK)
        return pin_err;
    pin_err = gpio_set_direction(cs, GPIO_MODE_OUTPUT);
    if (pin_err != ESP_OK)
        return pin_err;
    spi_bus_config_t bus{};
    bus.mosi_io_num = 2;
    bus.miso_io_num = 3;
    bus.sclk_io_num = 0;
    bus.quadwp_io_num = bus.quadhd_io_num = -1;
    auto err = spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_DISABLED);
    if (err != ESP_OK)
        return err;
    spi_device_interface_config_t device{};
    device.clock_speed_hz = cfg::link_hz;
    device.spics_io_num = -1;
    device.queue_size = 1;
    err = spi_bus_add_device(SPI2_HOST, &device, &peer);
    if (err == ESP_OK) {
        gpio_config_t input{};
        input.pin_bit_mask = 1ULL << irq;
        input.mode = GPIO_MODE_INPUT;
        input.pull_down_en = GPIO_PULLDOWN_ENABLE;
        err = gpio_config(&input);
        if (err == ESP_OK)
            return ESP_OK;
        spi_bus_remove_device(peer);
        peer = nullptr;
    }
    spi_bus_free(SPI2_HOST);
    return err;
}

bool peer_ready() { return gpio_get_level(irq); }

namespace wake {
namespace {
TaskHandle_t target{};

void IRAM_ATTR on_ready(void *arg) {
    BaseType_t yield = pdFALSE;
    vTaskNotifyGiveFromISR(static_cast<TaskHandle_t>(arg), &yield);
    if (yield)
        portYIELD_FROM_ISR();
}
} // namespace

esp_err_t attach(TaskHandle_t task) {
    if (!peer)
        return ESP_ERR_INVALID_STATE;
    auto err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE)
        return err;
    err = gpio_set_intr_type(irq, GPIO_INTR_DISABLE);
    if (err != ESP_OK)
        return err;
    err = gpio_isr_handler_add(irq, on_ready, task);
    if (err == ESP_OK) {
        target = task;
        mask();
    }
    return err;
}

void mask() {
    gpio_intr_disable(irq);
    gpio_set_intr_type(irq, GPIO_INTR_DISABLE);
}

void detach() {
    mask();
    gpio_isr_handler_remove(irq);
    target = nullptr;
}

esp_err_t arm() {
    auto err = gpio_set_intr_type(irq, GPIO_INTR_POSEDGE);
    if (err == ESP_OK)
        err = gpio_intr_enable(irq);
    // The RP may already have posted a message while the interrupt was masked.
    if (err == ESP_OK && peer_ready())
        xTaskNotifyGive(target);
    return err;
}

void pulse_cs() {
    if (!peer)
        return;
    // No SCLK edges: a parked slave resumes its normal byte handshake after CS rises.
    gpio_set_level(cs, 0);
    esp_rom_delay_us(120);
    gpio_set_level(cs, 1);
}
} // namespace wake

esp_err_t exchange(std::uint8_t request, std::uint8_t &reply) {
    if (!peer || !peer_ready())
        return ESP_ERR_INVALID_STATE;
    spi_transaction_t t{};
    t.flags = SPI_TRANS_USE_TXDATA | SPI_TRANS_USE_RXDATA;
    t.length = 8;
    t.tx_data[0] = request;
    auto err = gpio_set_level(cs, 0);
    if (err != ESP_OK)
        return err;
    err = spi_device_polling_transmit(peer, &t);
    if (err == ESP_OK) {
        // RP2350B acknowledges the byte by lowering IRQ until CS is released.
        const auto deadline = esp_timer_get_time() + 5000;
        while (peer_ready() && esp_timer_get_time() < deadline) {
        }
        if (peer_ready())
            err = ESP_ERR_TIMEOUT;
    }
    const auto release = gpio_set_level(cs, 1);
    if (err == ESP_OK && release != ESP_OK)
        return release;
    if (err == ESP_OK)
        reply = t.rx_data[0];
    return err;
}
} // namespace board
