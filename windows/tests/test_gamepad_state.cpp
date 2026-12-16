#include "rtc/GamepadState.h"
#include <array>
#include <cassert>

int main() {
    using namespace tv;
    std::array<uint8_t, 18> bytes{0x07, 1, 0, 0, 0, 1, 0x10, 1, 128, 255,
                                 0xff, 0x7f, 0xff, 0x7f, 0x00, 0x80, 0x00, 0xc0};
    GamepadState state;
    assert(!state.receive(bytes.data(), 17, 10));
    assert(state.receive(bytes.data(), bytes.size(), 10));
    assert(state.active() && state.report().buttons == 0x1001);
    assert(state.report().lt == 128 && state.report().rt == 255);
    assert(state.report().lx == 32767 && state.report().ly == 32767);
    assert(state.report().rx == -32768 && state.report().ry == -16384);
    assert(!state.receive(bytes.data(), bytes.size(), 300));
    assert(!state.expire(359));
    assert(state.expire(360));
    assert(!state.active() && state.report().buttons == 0 && state.report().rt == 0);
    assert(!state.receive(bytes.data(), bytes.size(), 370));
    bytes[1] = 2;
    assert(state.receive(bytes.data(), bytes.size(), 380));
    bytes[1] = 3; bytes[7] = 2;
    assert(!state.receive(bytes.data(), bytes.size(), 400));
    bytes[7] = 0;
    assert(state.receive(bytes.data(), bytes.size(), 410));
    assert(!state.active() && state.report().ly == 0);
    bytes[7] = 1; bytes[1] = 2;
    assert(!state.receive(bytes.data(), bytes.size(), 420));
    GamepadState wrap;
    bytes[1] = 255; bytes[2] = 255; bytes[3] = 255; bytes[4] = 255;
    assert(wrap.receive(bytes.data(), bytes.size(), 1));
    bytes[1] = 0; bytes[2] = 0; bytes[3] = 0; bytes[4] = 0;
    assert(wrap.receive(bytes.data(), bytes.size(), 2));
}
