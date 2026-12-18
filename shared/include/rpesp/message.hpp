#pragma once

#include <array>
#include <cstdint>

namespace rpesp {
struct Message {
    uint16_t type{};
    uint32_t value{};
    uint8_t size{};
    std::array<uint8_t, 20> payload{};
};

inline constexpr unsigned event_capacity = 8;
} // namespace rpesp
