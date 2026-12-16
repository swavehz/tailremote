#include "rtc/Gamepad.h"
#include <windows.h>
#include <Xinput.h>
#include <array>
#include <cstdio>

static bool read(DWORD i, XINPUT_STATE& s) { return XInputGetState(i, &s) == ERROR_SUCCESS; }

int main() {
    std::array<bool, XUSER_MAX_COUNT> occupied{};
    for (DWORD i = 0; i < occupied.size(); ++i) {
        XINPUT_STATE s{};
        occupied[i] = read(i, s);
        std::printf("baseline slot %lu = %s\n", i, occupied[i] ? "occupied" : "free");
    }
    tv::Gamepad gamepad;
    std::array<uint8_t, 18> bytes{7, 0, 0, 0, 0, 1, 0x10, 1, 128, 255,
                                 0x39, 0x30, 0, 0, 0xc7, 0xcf, 0, 0};
    DWORD found = XUSER_MAX_COUNT;
    for (int n = 0; n < 30 && found == XUSER_MAX_COUNT; ++n) {
        bytes[1]++;
        gamepad.receive(bytes.data(), bytes.size());
        Sleep(80);
        for (DWORD i = 0; i < occupied.size(); ++i) {
            XINPUT_STATE s{};
            if (!occupied[i] && read(i, s) && s.Gamepad.wButtons == (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_DPAD_UP)
                && s.Gamepad.bLeftTrigger == 128 && s.Gamepad.bRightTrigger == 255
                && s.Gamepad.sThumbLX == 12345 && s.Gamepad.sThumbRX == -12345) {
                found = i;
                break;
            }
        }
    }
    if (found == XUSER_MAX_COUNT) {
        std::puts("FAIL no new XInput slot showed expected button/trigger/axis state");
        return 1;
    }
    std::printf("PASS XInput slot %lu: buttons, analog triggers, signed axes\n", found);
    bool neutral = false, removed = false;
    const auto deadline = GetTickCount64() + 1300;
    while (GetTickCount64() < deadline) {
        XINPUT_STATE s{};
        if (!read(found, s)) { removed = true; break; }
        if (s.Gamepad.wButtons == 0 && s.Gamepad.bLeftTrigger == 0 && s.Gamepad.bRightTrigger == 0
            && s.Gamepad.sThumbLX == 0 && s.Gamepad.sThumbRX == 0) neutral = true;
        Sleep(10);
    }
    std::printf("%s after packet silence: virtual pad %s%s\n", removed ? "PASS" : "FAIL",
                removed ? "removed" : "still connected", neutral ? " (neutral report observed)" : "");
    return removed ? 0 : 2;
}
