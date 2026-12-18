#pragma once

#include "local.hpp"
#include "rp.hpp"

namespace rpesp {
enum class I2cBus { local, remote };

// Non-owning device address. Each operation issues exactly one bus transaction.
class I2cDevice {
    I2cBus bus_;
    unsigned address_;

public:
    constexpr I2cDevice(I2cBus bus, unsigned address) : bus_(bus), address_(address) {}

    [[nodiscard]] esp_err_t transfer(std::span<const uint8_t> tx, std::span<uint8_t> rx) const {
        if (address_ < 0x08 || address_ > 0x77 || (tx.empty() && rx.empty()))
            return ESP_ERR_INVALID_ARG;
        switch (bus_) {
        case I2cBus::local:
            return board::local_i2c(address_, tx, rx);
        case I2cBus::remote:
            return rp::i2c(1, address_, tx, rx);
        }
        return ESP_ERR_INVALID_ARG;
    }

    [[nodiscard]] esp_err_t read_register(uint8_t reg, std::span<uint8_t> data) const {
        if (data.empty())
            return ESP_ERR_INVALID_ARG;
        return transfer({&reg, 1}, data);
    }

    [[nodiscard]] esp_err_t write_register(uint8_t reg, uint8_t value) const {
        const uint8_t bytes[]{reg, value};
        return transfer(bytes, {});
    }
};
} // namespace rpesp
