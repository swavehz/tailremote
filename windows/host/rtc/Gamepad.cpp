#include "Gamepad.h"
#include <windows.h>
#include <ViGEm/Client.h>
#include <chrono>
#include <system_error>

namespace tv {
namespace {
class VirtualPad {
public:
    ~VirtualPad() { close(); }
    bool open() {
        client_ = vigem_alloc();
        if (!client_) return false;
        if (!VIGEM_SUCCESS(vigem_connect(client_))) return false;
        target_ = vigem_target_x360_alloc();
        if (!target_) return false;
        return attached_ = VIGEM_SUCCESS(vigem_target_add(client_, target_));
    }
    bool update(GamepadReport p) {
        const XUSB_REPORT report{p.buttons, p.lt, p.rt, p.lx, p.ly, p.rx, p.ry};
        return VIGEM_SUCCESS(vigem_target_x360_update(client_, target_, report));
    }
    bool attached() const { return attached_; }
    void close() {
        if (!client_) return;
        if (attached_) {
            update({});
            vigem_target_remove(client_, target_);
        }
        vigem_disconnect(client_);
        if (target_) vigem_target_free(target_);
        vigem_free(client_);
        target_ = nullptr;
        client_ = nullptr;
        attached_ = false;
    }
private:
    PVIGEM_CLIENT client_{};
    PVIGEM_TARGET target_{};
    bool attached_{};
};
}

Gamepad::~Gamepad() {
    deactivate();
    if (worker_.joinable()) worker_.join();
}

void Gamepad::deactivate() {
    std::lock_guard lock(mutex_);
    stopped_ = true;
    changed_.notify_one();
}

void Gamepad::receive(const uint8_t* bytes, size_t size) {
    std::lock_guard lock(mutex_);
    if (stopped_ || !state_.receive(bytes, size, GetTickCount64())) return;
    if (state_.active() && !worker_.joinable()) worker_ = std::thread(&Gamepad::run, this);
    changed_.notify_one();
}

void Gamepad::run() {
    using namespace std::chrono_literals;
    VirtualPad pad;
    GamepadReport applied;
    bool openFailed = false;
    uint64_t retryAt = 0;
    uint64_t refreshAt = 0;
    std::unique_lock lock(mutex_);
    while (!stopped_) {
        const auto now = GetTickCount64();
        state_.expire(now);
        const auto active = state_.active();
        const auto desired = state_.report();
        if ((!active && pad.attached()) || (active && pad.attached() && (desired != applied || now >= refreshAt)) ||
            (active && !pad.attached() && now >= retryAt)) {
            lock.unlock();
            if (!active) {
                pad.close();
                applied = {};
            } else if (!pad.attached()) {
                if (!pad.open()) {
                    pad.close();
                    retryAt = GetTickCount64() + 5000;
                    if (!openFailed) OutputDebugStringW(L"TailRemote gamepad: ViGEm virtual controller unavailable\n");
                    openFailed = true;
                } else {
                    openFailed = false;
                }
            } else if (pad.update(desired)) {
                applied = desired;
                // ViGEm may accept the first report before XInput finishes enumerating.
                refreshAt = GetTickCount64() + 100;
            } else {
                pad.close();
                applied = {};
                retryAt = GetTickCount64() + 5000;
                OutputDebugStringW(L"TailRemote gamepad: ViGEm report update failed\n");
            }
            lock.lock();
            continue;
        }
        if (active) changed_.wait_for(lock, 25ms);
        else changed_.wait(lock);
    }
    lock.unlock();
    pad.close();
}
}
