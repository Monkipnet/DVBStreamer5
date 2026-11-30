#pragma once
#include <chrono>
namespace dvbstreamer5::media {
// One gate per stream/worker; serialize access with the owning queue mutex.
class SteadyWarningGate {
public:
    using Clock = std::chrono::steady_clock;
    bool allow(Clock::time_point now) noexcept {
        if (initialized_ && now - last_ < std::chrono::seconds(5)) return false;
        last_ = now;
        initialized_ = true;
        return true;
    }
private:
    bool initialized_ = false;
    Clock::time_point last_{};
};
}
