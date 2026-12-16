#pragma once
#include "GamepadState.h"
#include <condition_variable>
#include <mutex>
#include <thread>

namespace tv {
class Gamepad {
public:
    ~Gamepad();
    void receive(const uint8_t* bytes, size_t size);
    void deactivate();
private:
    void run();
    std::mutex mutex_;
    std::condition_variable changed_;
    GamepadState state_;
    bool stopped_{};
    std::thread worker_;
};
}
