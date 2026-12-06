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
    using Clock = std::chrono::steady_clock;
    void enableAdaptive() noexcept { adaptive_=true; }
    bool adaptive() const noexcept { return adaptive_; }
    bool pending() const noexcept { return debt_>Ns::zero(); }
    std::uint64_t limitUs() const noexcept { return adaptive_?2000000ULL:500000ULL; }
    std::uint64_t pausedUs() const noexcept { return us(paused_); }
    std::uint64_t outageResets() const noexcept { return outageResets_; }
    std::uint64_t timeoutResets() const noexcept { return timeoutResets_; }
    void reanchor(Ns late) noexcept {
        if (late <= Ns::zero()) return;
        const auto limit = std::chrono::duration_cast<Ns>(std::chrono::milliseconds(adaptive_?2000:500));
        if (!pending()) started_=false;
        if (late > limit) {
            abandoned_ += debt_ + late;
            debt_ = Ns::zero();
            started_=false;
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
    // V668: only qualified copy observers use this path. Keep short-stall
    // debt, but never accelerate an empty or stale source. The reserve is
    // a conservative FIFO heuristic, not a receiver T-STD buffer model.
    Ns adaptiveCorrection(Ns nominal,Clock::time_point now,bool ready,
                          bool outage,std::uint64_t reserveMs) noexcept {
        if(!adaptive_)return correction(nominal);
        if(!pending()){started_=false;return Ns::zero();}
        if(outage){++outageResets_;reset();return Ns::zero();}
        if(!started_){started_=true;startedAt_=now;}
        if(now-startedAt_>=std::chrono::seconds(180)){
            ++timeoutResets_;reset();return Ns::zero();
        }
        if(!ready||reserveMs<150ULL){paused_+=nominal;return Ns::zero();}
        // >=300ms media reserve: at most +2%; 150..299ms: at most +1%.
        const auto step=(std::min)(debt_,nominal/(reserveMs>=300ULL?51:101));
        debt_-=step;recovered_+=step;
        if(!pending())started_=false;
        return step;
    }
    void reset() noexcept { abandoned_ += debt_; debt_ = Ns::zero(); started_=false; }
    std::uint64_t pendingUs() const noexcept { return us(debt_); }
    std::uint64_t recoveredUs() const noexcept { return us(recovered_); }
    std::uint64_t abandonedUs() const noexcept { return us(abandoned_); }
private:
    static std::uint64_t us(Ns v) noexcept {
        return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(v).count());
    }
    Ns debt_{}, recovered_{}, abandoned_{}, paused_{};
    bool adaptive_=false,started_=false;
    Clock::time_point startedAt_{};
    std::uint64_t outageResets_=0,timeoutResets_=0;
};
}
