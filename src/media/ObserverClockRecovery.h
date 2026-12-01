#pragma once
#include <algorithm>
#include <chrono>
#include <cstdint>

namespace dvbstreamer5::media::mpegts {
// Only the non-WISI observer's wall clock uses this policy. The TS slot
// counter and packet contents are unaffected.
class ObserverClockRecovery {
public:
    using Ns = std::chrono::nanoseconds;
    void reanchor(Ns late) noexcept {
        if (late <= Ns::zero()) return;
        const auto limit = std::chrono::duration_cast<Ns>(std::chrono::milliseconds(500));
        if (late > limit) {
            abandoned_ += debt_ + late;
            debt_ = Ns::zero();
            return;
        }
        const auto added = (std::min)(late, limit - debt_);
        debt_ += added;
        abandoned_ += late - added;
    }
    Ns correction(Ns nominal) noexcept {
        // 1/51 of a nominal period means at most 2% extra scheduled rate.
        const auto step = (std::min)(debt_, nominal / 51);
        debt_ -= step;
        recovered_ += step;
        return step;
    }
    void reset() noexcept { abandoned_ += debt_; debt_ = Ns::zero(); }
    std::uint64_t pendingUs() const noexcept { return us(debt_); }
    std::uint64_t recoveredUs() const noexcept { return us(recovered_); }
    std::uint64_t abandonedUs() const noexcept { return us(abandoned_); }
private:
    static std::uint64_t us(Ns v) noexcept {
        return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(v).count());
    }
    Ns debt_{}, recovered_{}, abandoned_{};
};
}
