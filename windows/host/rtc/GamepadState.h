#pragma once
#include <cstddef>
#include <cstdint>

namespace tv {
struct GamepadReport {
    uint16_t buttons{};
    uint8_t lt{}, rt{};
    int16_t lx{}, ly{}, rx{}, ry{};
    bool operator==(const GamepadReport&) const = default;
};

class GamepadState {
public:
    static constexpr uint8_t tag = 0x07;
    static constexpr uint64_t timeoutMs = 350;
    bool receive(const uint8_t* p, size_t size, uint64_t now) {
        if (!p || size != 18 || p[0] != tag || p[7] > 1) return false;
        const uint32_t seq = u16(p + 1) | (uint32_t(u16(p + 3)) << 16);
        const auto delta = seq - seq_;
        if (seen_ && (delta == 0 || delta >= 0x80000000u)) return false;
        seen_ = true;
        seq_ = seq;
        seenAt_ = now;
        active_ = p[7] != 0;
        report_ = active_ ? GamepadReport{uint16_t(u16(p + 5) & 0xf3ff), p[8], p[9],
            i16(p + 10), i16(p + 12), i16(p + 14), i16(p + 16)} : GamepadReport{};
        return true;
    }
    bool expire(uint64_t now) {
        if (!active_ || now - seenAt_ < timeoutMs) return false;
        active_ = false;
        report_ = {};
        return true;
    }
    bool active() const { return active_; }
    GamepadReport report() const { return report_; }
private:
    static uint16_t u16(const uint8_t* p) { return uint16_t(p[0] | (unsigned(p[1]) << 8)); }
    static int16_t i16(const uint8_t* p) {
        const int value = u16(p);
        return static_cast<int16_t>(value < 32768 ? value : value - 65536);
    }
    uint32_t seq_{};
    uint64_t seenAt_{};
    bool seen_{};
    bool active_{};
    GamepadReport report_{};
};
}
