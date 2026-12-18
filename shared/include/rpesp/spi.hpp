#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <type_traits>

namespace rpesp {
struct SpiSettings {
    unsigned mode = 0;
    unsigned khz = 0; // zero selects the board default

    constexpr bool valid() const { return mode < 4 && khz <= 65535; }
};

// Single CS assertion even for a command followed by a read. Transfer may be
// any callable returning the platform's native status.
template <class Transfer, auto invalid> class SpiDevice {
    Transfer exchange;
    using Tx = std::span<const uint8_t>;
    using Rx = std::span<uint8_t>;

public:
    static constexpr unsigned limit = 32;

    explicit constexpr SpiDevice(Transfer fn) : exchange(fn) {}

    [[nodiscard]] auto transfer(Tx tx, Rx rx) const {
        if (tx.empty() || tx.size() != rx.size() || tx.size() > limit)
            return invalid;
        return exchange(tx, rx);
    }

    [[nodiscard]] auto write_read(Tx command, Rx response, uint8_t fill = 0xff) const {
        if (command.size() > limit || response.size() > limit - command.size() ||
            (command.empty() && response.empty()))
            return invalid;
        std::array<uint8_t, limit> tx{}, rx{};
        tx.fill(fill);
        std::copy(command.begin(), command.end(), tx.begin());
        const auto n = command.size() + response.size();
        const auto result = exchange(Tx(tx).first(n), Rx(rx).first(n));
        // The native RP and IDF APIs have different success values.
        if constexpr (std::is_same_v<decltype(invalid), bool>) {
            if (!result)
                return result;
        } else if (result != 0)
            return result;
        std::copy_n(rx.begin() + command.size(), response.size(), response.begin());
        return result;
    }
};
} // namespace rpesp
