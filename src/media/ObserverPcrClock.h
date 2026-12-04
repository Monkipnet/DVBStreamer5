#pragma once

#include <cstdint>
#include <string_view>

namespace dvbstreamer5::media::mpegts {

// V652: bounded experimental output clock for a selected transcoded SPTS.
// The first emitted source PCR sets the phase. PES timestamps are untouched.
// A large source/output phase error cannot safely be hidden by restamping:
// signal a discontinuity on that original PCR and latch off. V662 permits
// a separately proven recovery only after an observed drained input outage.
class ObserverPcrClock {
public:
    static constexpr std::uint64_t kHz = 27000000ULL;
    static constexpr std::uint64_t kWrap = (1ULL << 33U) * 300ULL;
    static constexpr std::uint64_t kMaxPhaseTicks = kHz / 4ULL;
    static constexpr std::uint64_t kExtraBitrate = 75200ULL;

    struct Result { std::uint64_t ticks; bool guard; };

    static bool selected(std::string_view id, const char* list) noexcept {
        if (id.empty() || !list) return false;
        std::string_view remaining(list);
        while (!remaining.empty()) {
            const auto comma = remaining.find(',');
            if (remaining.substr(0, comma) == id) return true;
            if (comma == std::string_view::npos) break;
            remaining.remove_prefix(comma + 1);
        }
        return false;
    }

    static bool selectedByDefault(std::string_view id, const char* selector) noexcept {
        return !id.empty() && (!selector || selected(id, selector));
    }

    bool active() const noexcept { return anchored_ && !guardTripped_; }
    bool guardTripped() const noexcept { return guardTripped_; }
    std::uint64_t maxPhaseTicks() const noexcept { return maxPhaseTicks_; }
    std::uint64_t restamped() const noexcept { return restamped_; }
    std::int64_t lastPhaseTicks() const noexcept { return lastPhaseTicks_; }
    std::uint64_t acceptedNativePhases() const noexcept { return acceptedNativePhases_; }

    // Ordinary phase/deadline guards cannot acquire outage permission.
    bool suspendForOutage() noexcept {
        if (!active()) return false;
        guardTripped_ = outageRecoveryAllowed_ = true;
        return true;
    }
    // V663 caller must prove a recovered outage, recent anchor starvation
    // and an unused retry budget. Never authorize actual unsafe deadlines.
    bool allowReservoirRetry(bool verified) noexcept {
        if (!guardTripped_ || outageRecoveryAllowed_ || !verified ||
            lastPhaseTicks_ <= static_cast<std::int64_t>(kMaxPhaseTicks)) return false;
        outageRecoveryAllowed_ = true;
        return true;
    }
    void noteOutageReturn(std::uint64_t sourceTicks, std::uint64_t slot,
                          std::uint64_t bitrate) noexcept {
        if (!outageRecoveryAllowed_) return;
        lastPhaseTicks_ = signedDelta(predict(slot, bitrate), sourceTicks);
        const auto magnitude = static_cast<std::uint64_t>(
            lastPhaseTicks_ < 0 ? -lastPhaseTicks_ : lastPhaseTicks_);
        if (magnitude > maxPhaseTicks_) maxPhaseTicks_ = magnitude;
    }
    bool recoverAfterOutage(std::uint64_t sourceTicks, std::uint64_t slot,
                            bool verified) noexcept {
        if (!guardTripped_ || !outageRecoveryAllowed_ || !verified) return false;
        anchorTicks_ = previousSourceTicks_ = sourceTicks % kWrap;
        anchorSlot_ = slot;
        anchored_ = true;
        guardTripped_ = outageRecoveryAllowed_ = false;
        lastPhaseTicks_ = 0;
        return true;
    }

    std::uint64_t predict(std::uint64_t slot, std::uint64_t bitrate) const noexcept {
        if (bitrate == 0 || slot < anchorSlot_) return anchorTicks_;
        const auto elapsed = static_cast<std::uint64_t>(
            static_cast<unsigned __int128>(slot - anchorSlot_) * 1504ULL * kHz / bitrate);
        return (anchorTicks_ + elapsed % kWrap) % kWrap;
    }

    // V654: do not let lookahead move a real PCR too far ahead of its
    // source phase; leave a margin to the unchanged 250-ms guard.
    bool permitsEarlyOriginal(std::uint64_t slot, std::uint64_t bitrate,
                              std::uint64_t sourceTicks) const noexcept {
        return !active() || signedDelta(predict(slot, bitrate), sourceTicks) >=
            -static_cast<std::int64_t>(kHz * 230ULL / 1000ULL);
    }

    bool canInsert(std::uint64_t slot, std::uint64_t bitrate,
                   std::uint64_t nextSourceTicks, bool nextDiscontinuity,
                   bool nativeDtsFits = false) const noexcept {
        // Do not fabricate PCR in a source outage or across a known clock reset.
        // The caller must have the next original PCR in the queued transport.
        return active() && !nextDiscontinuity &&
            (nativeDtsFits || signedDelta(predict(slot, bitrate), nextSourceTicks) <=
                static_cast<std::int64_t>(kMaxPhaseTicks));
    }

    Result observe(std::uint64_t sourceTicks, std::uint64_t slot,
                   std::uint64_t bitrate, bool discontinuity,
                   bool nativeDtsFits = false, bool deadlineUnsafe = false) noexcept {
        sourceTicks %= kWrap;
        if (guardTripped_) return {sourceTicks, false};
        if (!anchored_ || discontinuity) {
            anchored_ = true;
            anchorTicks_ = sourceTicks;
            anchorSlot_ = slot;
            lastPhaseTicks_ = 0;
            previousSourceTicks_ = sourceTicks;
            return {sourceTicks, false};
        }
        const auto candidate = predict(slot, bitrate);
        const auto phase = signedDelta(candidate, sourceTicks);
        lastPhaseTicks_ = phase;
        const auto magnitude = static_cast<std::uint64_t>(phase < 0 ? -phase : phase);
        if (magnitude > maxPhaseTicks_) maxPhaseTicks_ = magnitude;
        // Positive phase can be a late physical placement of a native
        // DTS-minus-500-ms reference, not an invalid receiver clock.
        // Only a verified complete upcoming bracket may permit this case.
        const auto sourceStep = signedDelta(sourceTicks, previousSourceTicks_);
        previousSourceTicks_ = sourceTicks;
        const bool exception = phase > static_cast<std::int64_t>(kMaxPhaseTicks) &&
            nativeDtsFits && sourceStep > 0 && sourceStep <= static_cast<std::int64_t>(kHz);
        if (deadlineUnsafe || (magnitude > kMaxPhaseTicks && !exception)) {
            guardTripped_ = true;
            return {sourceTicks, true};
        }
        if (exception) ++acceptedNativePhases_;
        if (candidate != sourceTicks) ++restamped_;
        return {candidate, false};
    }

private:
    static std::int64_t signedDelta(std::uint64_t a, std::uint64_t b) noexcept {
        const auto forward = (a % kWrap + kWrap - b % kWrap) % kWrap;
        return forward < kWrap / 2ULL ? static_cast<std::int64_t>(forward)
            : -static_cast<std::int64_t>(kWrap - forward);
    }
    bool anchored_ = false, guardTripped_ = false, outageRecoveryAllowed_ = false;
    std::uint64_t anchorTicks_ = 0, anchorSlot_ = 0;
    std::uint64_t maxPhaseTicks_ = 0, restamped_ = 0;
    std::int64_t lastPhaseTicks_ = 0;
    std::uint64_t previousSourceTicks_ = 0, acceptedNativePhases_ = 0;
};

} // namespace dvbstreamer5::media::mpegts
