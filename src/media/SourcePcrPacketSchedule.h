#pragma once

#include <cstdint>
#include <cstddef>
#include <deque>

namespace dvbstreamer5::media::mpegts {

// Maps useful-packet positions onto the reference PID's PCR timeline. Unlike
// an averaged useful bitrate, the bracketing PCR interval follows VBR changes
// already held in the startup reservoir. No packet bytes or sender deadlines
// are changed here. Missing lookahead uses the last interval, never drops data.
class SourcePcrPacketSchedule {
public:
    void observe(std::uint64_t index, std::uint64_t pcr, bool discontinuity) {
        if (anchors_.empty()) {
            anchors_.push_back({index, 0, false});
            previousPcr_ = pcr;
            return;
        }
        const auto previous = anchors_.back();
        if (index <= previous.index) return;
        const auto packets = index - previous.index;
        const auto delta = (pcr + kWrap - previousPcr_) % kWrap;
        if (!discontinuity && delta == 0) return; // repeated source PCR
        const bool boundary = discontinuity || delta > kHz * 10ULL;
        std::uint64_t elapsed;
        if (!discontinuity && delta > 0 && delta <= kHz * 10ULL) {
            intervalTicks_ = delta;
            intervalPackets_ = packets;
            elapsed = delta;
        } else if (ready()) {
            // An explicit clock reset (or damaged PCR) must not reinterpret
            // packets still queued before the reset. Bridge only this boundary
            // using the last known interval; subsequent PCRs define a new one.
            elapsed = static_cast<std::uint64_t>(
                static_cast<unsigned __int128>(packets) * intervalTicks_ /
                intervalPackets_);
        } else {
            anchors_.clear();
            anchors_.push_back({index, 0, false});
            previousPcr_ = pcr;
            return;
        }
        anchors_.push_back({index, previous.ticks + elapsed, boundary});
        previousPcr_ = pcr;
    }

    // Preserve the source packet mapping; rebase only the physical epoch.
    void restartOutputAnchor() noexcept { anchored_ = false; }

    bool ready() const noexcept { return intervalPackets_ != 0; }

    bool hasLookahead(std::uint64_t index) const noexcept {
        return ready() && anchors_.size() > 1 && anchors_.back().index > index;
    }

    // Startup proof: at least two valid forward PCR intervals with a
    // bounded continuous span ahead of the next packet. Never infer this
    // from the half-second averaged useful bitrate estimator.
    bool hasContinuousLookahead(std::uint64_t index, std::uint64_t minTicks) const noexcept {
        if (!ready() || anchors_.size() < 3) return false;
        for (std::size_t i = 0; i + 2 < anchors_.size(); ++i) {
            const auto& left = anchors_[i];
            if (anchors_[i+1].index <= index) continue;
            unsigned intervals = 0;
            for (std::size_t j = i+1; j < anchors_.size() && intervals < 64; ++j) {
                const auto& a = anchors_[j];
                const auto& prev = anchors_[j-1];
                if (a.boundary || a.ticks <= prev.ticks ||
                    a.ticks - prev.ticks > kHz / 10ULL) return false;
                ++intervals;
                if (intervals >= 2 && a.ticks-left.ticks >= minTicks) return true;
            }
            return false;
        }
        return false;
    }

    void discardBefore(std::uint64_t index) noexcept {
        while (anchors_.size() > 2 && index >= anchors_[1].index)
            anchors_.pop_front();
    }

    bool due(std::uint64_t index, std::uint64_t slot, std::uint64_t bitrate,
             bool anticipateBursts = false, bool* advanced = nullptr,
             bool extendedBurstLookahead = false) {
        if (advanced) *advanced = false;
        if (!ready() || anchors_.empty() || bitrate == 0) return false;
        discardBefore(index);
        const auto& left = anchors_.front();
        auto ticks = intervalTicks_;
        auto packets = intervalPackets_;
        if (anchors_.size() > 1 && index <= anchors_[1].index) {
            ticks = anchors_[1].ticks - left.ticks;
            packets = anchors_[1].index - left.index;
        } else if (anchors_.size() > 1) {
            // Extrapolation past the newest PCR uses its own last interval.
            ticks = anchors_.back().ticks - left.ticks;
            packets = anchors_.back().index - left.index;
        }
        const auto position = static_cast<std::int64_t>(index) -
                              static_cast<std::int64_t>(left.index);
        const auto sourceTicks = static_cast<std::int64_t>(left.ticks) +
            static_cast<std::int64_t>(
                static_cast<__int128>(position) * ticks / packets);
        if (!anchored_) {
            sourceAnchor_ = sourceTicks;
            slotAnchor_ = slot;
            anchored_ = true;
        }
        const auto sourceDelta = sourceTicks - sourceAnchor_;
        if (sourceDelta <= 0) return true;
        const auto elapsed = static_cast<unsigned __int128>(slot - slotAnchor_) * kSlotTicks;
        const auto nominal = static_cast<unsigned __int128>(sourceDelta) * bitrate;
        if (nominal <= elapsed) return true;

        // V653: use otherwise idle slots before a future large PES. The native
        // mux's video PCR anchor is DTS minus its 500-ms decoder preroll.
        // Work backwards from the upcoming anchor's nominal slot and reserve
        // enough physical slots to reach it in FIFO order, including PCR-only
        // overhead. This is bounded prefetch, not an unrestricted PCR PLL.
        const auto advanceTicks = extendedBurstLookahead ? kHz * 225ULL / 1000ULL : kHz / 5ULL;
        if (!anticipateBursts || nominal - elapsed >
                static_cast<unsigned __int128>(advanceTicks) * bitrate)
            return false; // V654 max 225 ms, old callers retain 200 ms
        const auto periodSlots = bitrate * 20ULL / (1504ULL * 1000ULL);
        if (periodSlots < 2) return false;
        unsigned inspected = 0;
        for (const auto& anchor : anchors_) {
            if (anchor.index <= index) continue;
            if (anchor.boundary || ++inspected > (extendedBurstLookahead ? 128U : 64U)) break;
            const auto future = static_cast<std::int64_t>(anchor.ticks);
            if (future - sourceTicks > static_cast<std::int64_t>(
                    kHz * (extendedBurstLookahead ? 2ULL : 1ULL))) break;
            const auto remaining = anchor.index - index;
            const auto extra = (remaining + periodSlots - 2ULL) / (periodSlots - 1ULL);
            const auto deadline = future - sourceAnchor_;
            if (deadline <= 0 || static_cast<unsigned __int128>(deadline) * bitrate <=
                    elapsed + static_cast<unsigned __int128>(remaining + extra) * kSlotTicks) {
                if (advanced) *advanced = true;
                return true;
            }
        }
        return false;
    }

private:
    struct Anchor { std::uint64_t index, ticks; bool boundary; };
    static constexpr std::uint64_t kHz = 27000000ULL;
    static constexpr std::uint64_t kWrap = (1ULL << 33U) * 300ULL;
    static constexpr std::uint64_t kSlotTicks = 1504ULL * kHz;
    std::deque<Anchor> anchors_;
    std::uint64_t previousPcr_ = 0;
    std::uint64_t intervalTicks_ = 0;
    std::uint64_t intervalPackets_ = 0;
    bool anchored_ = false;
    std::int64_t sourceAnchor_ = 0;
    std::uint64_t slotAnchor_ = 0;
};

} // namespace dvbstreamer5::media::mpegts
