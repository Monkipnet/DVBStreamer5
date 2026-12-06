#pragma once

#include "media/TransportStream.h"
#include "media/SourcePcrPacketSchedule.h"
#include "media/CbrOutputPcrSmoothingPolicy.h"
#include "media/ObserverClockRecovery.h"
#include "media/ObserverPcrClock.h"
#include "media/ObserverPesDeadline.h"
#include "media/ObserverAudioPriority.h"
#include "media/ObserverNativeDtsGuard.h"
#include "media/ObserverPcrReserve.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>

namespace dvbstreamer5::media::mpegts {

// WISI Chameleon MPEG-TS over UDP layout used by DVBStreamer5:
// seven 188-byte TS packets per UDP datagram = 1316 bytes.
inline constexpr std::size_t kPacketsPerCbrDatagram = 7;
using CbrDatagram = std::array<Packet, kPacketsPerCbrDatagram>;

// WISI-oriented transport remultiplexer.
//
// The physical UDP clock is intentionally owned by WisiCbrOutputWorker. This
// class owns only MPEG-TS shaping: source NULL removal, useful/NULL slot
// selection and PCR handling. Keeping those responsibilities separate prevents
// input delivery jitter and queue locks from moving the UDP transmission clock.
class CbrTsPacer {
public:
    explicit CbrTsPacer(std::uint64_t targetBitrate, bool sourceTimelinePacing = false,
                        bool smoothOutputPcr = false,
                        bool adaptiveObserverTimeline = false,
                        bool observerPcrSmoothing = false,
                        bool observerDeadlineScheduling = false,
                        bool observerNativeDtsGuard = false,
                        bool observerAdaptiveReserve = true,
                        bool copyEarlyTimeline = false);

    bool canEnqueue(const Packet& packet) const noexcept;
    bool enqueue(const Packet& packet);
    bool enqueueAt(
        const Packet& packet,
        std::chrono::steady_clock::time_point arrivalTime);

    // Build one complete 7x188 datagram. No sleeping and no deadline decisions
    // are made here; the dedicated WISI sender owns the physical clock.
    bool emitDatagram(
        std::chrono::steady_clock::time_point now,
        CbrDatagram& datagram);

    // Compatibility path used by non-UDP-CBR observed transports. Native WISI
    // UDP-CBR does not use this clock in V172.
    bool nextDatagram(
        std::chrono::steady_clock::time_point now,
        CbrDatagram& datagram);
    void reanchorDeadline(std::chrono::steady_clock::time_point now) noexcept;

    bool started() const noexcept;
    bool timingLocked() const noexcept;
    std::chrono::steady_clock::time_point nextDeadline() const noexcept;
    std::uint64_t observerLateReanchors() const noexcept { return observerLateReanchors_; }
    std::uint64_t observerLateReanchorUs() const noexcept { return observerLateReanchorUs_; }
    std::uint64_t observerRecoveryPendingUs() const noexcept { return observerRecovery_.pendingUs(); }
    std::uint64_t observerRecoveredUs() const noexcept { return observerRecovery_.recoveredUs(); }
    std::uint64_t observerRecoveryAbandonedUs() const noexcept { return observerRecovery_.abandonedUs(); }
    // Called before the observer worker starts; never changes WISI or transcode policy.
    void enableCopyAdaptiveClockRecovery() noexcept { if(copyEarlyTimeline_)observerRecovery_.enableAdaptive(); }
    bool copyAdaptiveClockRecovery() const noexcept { return observerRecovery_.adaptive(); }
    std::uint64_t observerRecoveryLimitUs() const noexcept { return observerRecovery_.limitUs(); }
    std::uint64_t observerRecoveryPausedUs() const noexcept { return observerRecovery_.pausedUs(); }
    std::uint64_t observerRecoveryOutageResets() const noexcept { return observerRecovery_.outageResets(); }
    std::uint64_t observerRecoveryTimeoutResets() const noexcept { return observerRecovery_.timeoutResets(); }
    bool copyRecoveryReady(std::chrono::steady_clock::time_point now) const noexcept;
    std::uint64_t targetBitrate() const noexcept;
    std::uint64_t sourcePayloadBitrate() const noexcept;
    std::uint64_t usefulPaceBitrate() const noexcept;
    std::size_t queuedPackets() const noexcept;
    std::size_t queuedBytes() const noexcept;
    std::uint64_t bufferedMediaMilliseconds() const noexcept;
    std::uint64_t sourceOverTargetWindows() const noexcept;
    std::uint64_t pcrRewriteCount() const noexcept;
    std::uint64_t pcrPidCount() const noexcept;
    std::size_t lastDatagramUsefulPackets() const noexcept;
    std::uint64_t outputSlots() const noexcept;
    bool sourcePllMode() const noexcept { return sourcePllMode_; }
    bool sourceTimelinePacing() const noexcept { return sourceTimelinePacing_; }
    bool outputPcrSmoothing() const noexcept { return outputPcrSmoothing_; }
    bool observerTimelineActive() const noexcept { return observerTimelineActive_; }
    bool copyEarlyTimeline() const noexcept { return copyEarlyTimeline_; }
    bool observerPcrSmoothingRequested() const noexcept { return observerPcrSmoothing_; }
    bool observerPcrSmoothingActive() const noexcept { return observerPcrClock_.active(); }
    bool observerPcrGuardTripped() const noexcept { return observerPcrClock_.guardTripped(); }
    std::uint64_t observerReservoirTarget() const noexcept { return observerRefillTargetBytes_; }
    std::uint64_t observerReservoirStable() const noexcept { return observerStableBytes_; }
    std::uint64_t observerReservoirReady() const noexcept { return observerRefillReadyBytes_; }
    std::uint64_t observerReservoirTimeouts() const noexcept { return observerRefillTimeouts_; }
    std::uint64_t observerReservoirRetries() const noexcept { return observerReservoirRetries_; }
    bool observerReservoirRefilling() const noexcept { return observerRefill_; }
    std::uint64_t observerOutages() const noexcept { return observerOutages_; }
    std::uint64_t observerRecoveries() const noexcept { return observerRecoveries_; }
    bool observerRecoveryPending() const noexcept { return observerOutagePending_; }
    std::uint64_t observerPcrRestamped() const noexcept { return observerPcrClock_.restamped(); }
    std::uint64_t observerPcrMaxPhaseUs() const noexcept { return observerPcrClock_.maxPhaseTicks() / 27ULL; }
    std::uint64_t observerPcrMaxGapUs() const noexcept {
        return static_cast<std::uint64_t>(static_cast<unsigned __int128>(
            observerPcrMaxGapSlots_) * 1504ULL * 1000000ULL / targetBitrate_);
    }
    std::uint64_t observerPcrDeferredSlots() const noexcept { return observerPcrDeferredSlots_; }
    std::uint64_t observerDeferredBudget() const noexcept { return observerDeferredBudget_; }
    bool observerAdaptiveReserve() const noexcept { return observerAdaptiveReserve_; }
    std::uint64_t observerEarlyPcrSlots() const noexcept { return observerEarlyPcrSlots_; }
    std::uint64_t observerFreshDeadlineLoans() const noexcept { return observerFreshDeadlineLoans_; }
    std::uint64_t observerReserveBorrowed() const noexcept { return observerReserve_.borrowed(); }
    std::uint64_t observerReserveDebt() const noexcept { return observerReserve_.debt(); }
    std::uint64_t observerReservePeakDebt() const noexcept { return observerReserve_.peakDebt(); }
    std::uint64_t observerReserveLimit() const noexcept { return reserveLimit_; }
    std::uint64_t observerReserveRateBypassed() const noexcept { return reserveRateBypassed_; }
    std::uint64_t observerReservePeakEstimate() const noexcept { return reservePeakEstimate_; }
    std::uint64_t observerReserveEstimate() const noexcept { return sourcePayloadBitrate_; }
    std::uint64_t observerReserveRateBlocked() const noexcept { return reserveRateBlocked_; }
    std::uint64_t observerReserveQueueBlocked() const noexcept { return reserveQueueBlocked_; }
    std::uint64_t observerReserveCreditBlocked() const noexcept { return reserveCreditBlocked_; }
    std::uint64_t observerReserveDtsBlocked() const noexcept { return reserveDtsBlocked_; }
    std::uint64_t observerDeferredRate() const noexcept { return observerDeferredRate_; }
    std::uint64_t observerDeferredQueue() const noexcept { return observerDeferredQueue_; }
    std::uint64_t observerDeferredAnchor() const noexcept { return observerDeferredAnchor_; }
    std::uint64_t observerDeferredUnsafe() const noexcept { return observerDeferredUnsafe_; }
    std::uint64_t observerDeferredClock() const noexcept { return observerDeferredClock_; }
    std::uint64_t observerPrefetchedPackets() const noexcept { return observerPrefetchedPackets_; }
    std::uint64_t observerAudioPriorityPackets() const noexcept { return observerAudioPriorityPackets_; }
    std::uint64_t observerAudioPriorityMaxDistance() const noexcept { return observerAudioPriorityMaxDistance_; }
    bool observerDeadlineScheduling() const noexcept { return observerDeadlineScheduling_; }
    bool observerNativeDtsGuard() const noexcept { return observerNativeDtsGuard_; }
    std::uint64_t observerDtsAcceptedPhases() const noexcept { return observerPcrClock_.acceptedNativePhases(); }
    std::uint64_t observerDtsRejectedPhases() const noexcept { return observerDtsRejectedPhases_; }
    std::uint64_t observerFallbackAudioPackets() const noexcept { return observerFallbackAudioPackets_; }
    std::uint64_t observerGuardHeadTsBytes() const noexcept { return observerGuardHeadTsBytes_; }
    std::uint64_t observerDeadlineViolations() const noexcept { return observerDeadlineViolations_; }
    std::int64_t observerPcrLastPhaseUs() const noexcept { return observerPcrClock_.lastPhaseTicks() / 27LL; }
    ObserverPesDeadline::Stats observerVideoDeadline() const noexcept { return observerPesDeadline_.video(); }
    ObserverPesDeadline::Stats observerAudioDeadline() const noexcept { return observerPesDeadline_.audio(); }
    std::uint64_t clockOnlyPcrPackets() const noexcept {
        return clockOnlyPcrPackets_;
    }

    // V176 keeps the per-stream controls backward-compatible with the existing
    // StreamManager wiring. The Web UI stores target bitrate in whole kbps and
    // uses the otherwise-unused sub-kbps remainder as a private carrier.
    //
    //   +699       = fixed-PCR mode, startup reservoir disabled (0 ms)
    //   +777       = legacy V175 source-PCR switch, default 3000-ms reservoir
    //   +799       = source-PCR mode, startup reservoir disabled (0 ms)
    //   +700..+729 = fixed-PCR mode, 500..15000-ms reservoir in 500-ms steps
    //   +800..+829 = source-PCR mode, 500..15000-ms reservoir in 500-ms steps
    //
    // The pacer removes every recognised carrier before transport timing, so
    // physical CBR remains the exact whole-kbps value shown in the UI.
    static constexpr std::uint64_t kNoStartupBufferMarker = 699ULL;
    static constexpr std::uint64_t kSourcePllBitrateMarker = 777ULL;
    static constexpr std::uint64_t kSourcePllNoStartupBufferMarker = 799ULL;
    static constexpr std::uint64_t kLegacyBufferMarkerBase = 700ULL;
    static constexpr std::uint64_t kSourcePllBufferMarkerBase = 800ULL;
    static constexpr std::uint64_t kBufferMarkerCount = 30ULL;
    static constexpr std::uint64_t kStartupBufferStepMs = 500ULL;
    static constexpr std::uint64_t kMinimumStartupBufferMs = 500ULL;
    static constexpr std::uint64_t kMaximumStartupBufferMs = 15000ULL;
    static constexpr std::uint64_t kDefaultStartupBufferMs = 3000ULL;

    static constexpr bool startupBufferDisabledEncodedTargetBitrate(
        std::uint64_t value) noexcept {
        if (value < 100000ULL + kNoStartupBufferMarker) return false;
        const std::uint64_t remainder = value % 1000ULL;
        return remainder == kNoStartupBufferMarker ||
            remainder == kSourcePllNoStartupBufferMarker;
    }

    static constexpr bool startupBufferEncodedTargetBitrate(
        std::uint64_t value) noexcept {
        if (value < 100000ULL + kLegacyBufferMarkerBase) return false;
        const std::uint64_t remainder = value % 1000ULL;
        const bool legacy = remainder >= kLegacyBufferMarkerBase &&
            remainder < kLegacyBufferMarkerBase + kBufferMarkerCount;
        const bool sourcePcr = remainder >= kSourcePllBufferMarkerBase &&
            remainder < kSourcePllBufferMarkerBase + kBufferMarkerCount;
        return legacy || sourcePcr;
    }

    static constexpr bool sourcePllEncodedTargetBitrate(
        std::uint64_t value) noexcept {
        if (value < 100000ULL + kLegacyBufferMarkerBase) return false;
        const std::uint64_t remainder = value % 1000ULL;
        return remainder == kSourcePllBitrateMarker ||
            remainder == kSourcePllNoStartupBufferMarker ||
            (remainder >= kSourcePllBufferMarkerBase &&
             remainder < kSourcePllBufferMarkerBase + kBufferMarkerCount);
    }

    static constexpr std::uint64_t decodeTargetBitrate(
        std::uint64_t value) noexcept {
        if (startupBufferDisabledEncodedTargetBitrate(value)) {
            return value - (value % 1000ULL);
        }
        if (value >= 100000ULL + kSourcePllBitrateMarker &&
            (value % 1000ULL) == kSourcePllBitrateMarker) {
            return value - kSourcePllBitrateMarker;
        }
        return startupBufferEncodedTargetBitrate(value)
            ? value - (value % 1000ULL)
            : value;
    }

    static constexpr std::uint64_t startupBufferMilliseconds(
        std::uint64_t value) noexcept {
        if (startupBufferDisabledEncodedTargetBitrate(value)) return 0ULL;
        if (!startupBufferEncodedTargetBitrate(value)) {
            return kDefaultStartupBufferMs;
        }
        const std::uint64_t remainder = value % 1000ULL;
        const std::uint64_t base = remainder >= kSourcePllBufferMarkerBase
            ? kSourcePllBufferMarkerBase
            : kLegacyBufferMarkerBase;
        return (remainder - base + 1ULL) * kStartupBufferStepMs;
    }

    // Kept for the existing diagnostics interface.
    std::size_t readySegments() const noexcept;
    std::uint64_t insufficientTargetSegments() const noexcept;

    static bool sourcePacketIsNull(const Packet& packet) noexcept;

    static constexpr std::size_t maximumQueuedBytes() noexcept {
        return kMaximumQueuedBytes;
    }

private:
    struct OutputPcrState {
        bool anchored = false;
        std::uint64_t sourceAnchorTicks = 0;
        std::uint64_t outputAnchorSlot = 0;

        // Historical V174 source-PLL state retained in the structure for binary
        // simplicity. V175+ source-PCR mode preserves provider PCR instead of
        // applying the failed output-slot phase chase.
        std::uint64_t previousSourceTicks = 0;
        std::uint64_t sourceElapsedTicks = 0;
        std::int64_t filteredPhaseTicks = 0;
        std::uint64_t previousOutputDeltaTicks = 0;
    };

    void advanceDeadline() noexcept;
    void makeNullPacket(Packet& packet) noexcept;
    void observeArrival(std::chrono::steady_clock::time_point now) noexcept;
    void observeSourcePcr(const Packet& packet) noexcept;
    void updateUsefulPace(std::chrono::steady_clock::time_point now) noexcept;
    bool restampPcr(Packet& packet, std::uint64_t outputSlot) noexcept;

    static bool isNullPacket(const Packet& packet) noexcept;
    static std::uint16_t packetPid(const Packet& packet) noexcept;
    static bool readPcr(
        const Packet& packet,
        std::uint64_t& pcrTicks,
        bool& discontinuity) noexcept;
    static bool writePcr(Packet& packet, std::uint64_t pcrTicks) noexcept;

    static constexpr std::size_t kMaximumQueuedBytes = 8 * 1024 * 1024;
    static constexpr std::uint64_t kMinimumBitrate = 100000;
    static constexpr std::uint64_t kMaximumBitrate = 200000000;
    static constexpr std::size_t kPidCount = 8192;

    const bool sourcePllMode_;
    const bool sourceTimelinePacing_;
    // V515: strictly opt-in, only for source-timeline transcoded UDP CBR.
    // Enables output-slot PCR and 20-ms PCR-only adaptation packets, without
    // touching the original MPEG-TS packet data or PES payload.
    const bool outputPcrSmoothing_;
    // V650: observer-only adaptive PCR lookahead, initially legacy rate pacing.
    const bool adaptiveObserverTimeline_;
    const bool copyEarlyTimeline_;
    const bool observerPcrSmoothing_;
    const bool observerDeadlineScheduling_;
    const bool observerNativeDtsGuard_;
    const bool observerAdaptiveReserve_;
    ObserverPcrReserve observerReserve_;
    std::uint64_t reserveRateBlocked_=0, reserveQueueBlocked_=0,
        reserveCreditBlocked_=0, reserveDtsBlocked_=0;
    std::uint64_t reserveLimit_=0, reserveRateBypassed_=0, reservePeakEstimate_=0;
    bool reserveVideoFits(std::uint64_t now, std::uint64_t minLeadUs = 50000ULL) const noexcept;
    std::uint64_t observerDtsRejectedPhases_ = 0, observerFallbackAudioPackets_ = 0;
    std::uint64_t observerGuardHeadTsBytes_ = 0, observerDeadlineViolations_ = 0;
    bool observerDeadlineUnsafe_ = false, observerFallbackAnchorValid_ = false;
    std::uint64_t observerFallbackPcr_ = 0, observerFallbackSlot_ = 0;
    bool nativeDtsFits(std::uint64_t head, std::uint64_t now,
                       std::uint64_t minLeadUs = 50000ULL) const noexcept;
    bool largeNativeBracketAhead() const noexcept;
    bool outageRecoveryFits(const Packet& packet, std::uint64_t sourceTicks,
                            std::uint64_t originalIndex) const noexcept;
    std::uint64_t observerEmptySlots_ = 0, observerRefillStart_ = 0;
    std::uint64_t observerOutages_ = 0, observerRecoveries_ = 0;
    bool observerOutagePending_ = false, observerRefill_ = false;
    bool observerOutageFirstPcr_ = false, observerRecoveryAnchorValid_ = false;
    std::uint64_t observerRecoveryPcr_ = 0, observerRecoverySlot_ = 0;
    // V663: frozen pre-outage reservoir estimate, bounded refill and one
    // evidence-gated retry per recovered outage. No change to healthy pacing.
    void sampleObserverReservoir() noexcept;
    void beginObserverRefill(bool retry) noexcept;
    bool observerReservoirRetryEligible(bool deadlineUnsafe) const noexcept;
    std::uint64_t observerStableBytes_ = 0, observerSampleSlot_ = 0;
    std::uint64_t observerRefillTargetBytes_ = 0, observerRefillReadyBytes_ = 0;
    std::uint64_t observerRefillTimeouts_ = 0, observerReservoirRetries_ = 0;
    std::uint64_t observerLastRecoverySlot_ = 0, observerLastStarvedSlot_ = 0;
    bool observerRetryUsed_ = false, observerStarvedSinceRecovery_ = false;
    bool trustedFallbackPcr(std::uint64_t& now) const noexcept;
    void observeDeadlinePacket(const Packet& packet, std::uint64_t now) noexcept;
    ObserverAudioPriority observerAudioPriority_;
    std::uint64_t observerAudioPriorityPackets_ = 0;
    std::uint64_t observerAudioPriorityMaxDistance_ = 0;
    ObserverPcrClock observerPcrClock_;
    ObserverPesDeadline observerPesDeadline_;
    std::uint64_t observerPrefetchedPackets_ = 0;
    struct ObserverPcrAnchor { std::uint64_t ticks, index; bool discontinuity, nativeVideo; };
    std::deque<ObserverPcrAnchor> observerPcrLookahead_;
    std::uint64_t observerPcrMaxGapSlots_ = 0;
    std::uint64_t observerPcrDeferredSlots_ = 0;
    std::uint64_t observerDeferredBudget_ = 0, observerDeferredAnchor_ = 0;
    std::uint64_t observerDeferredUnsafe_ = 0, observerDeferredClock_ = 0;
    std::uint64_t observerDeferredRate_ = 0, observerDeferredQueue_ = 0;
    void noteObserverPcr() noexcept;
    bool observerTimelineActive_ = false;
    SourcePcrPacketSchedule sourceSchedule_;
    std::uint64_t emittedUsefulPackets_ = 0;
    // V299 opt-in WISI-only reservoir assist (+809); not used by HTTP observers.
    const bool wisiReservoirAssist_;
    std::uint64_t targetBitrate_;
    std::deque<Packet> queuedPackets_;

    // Legacy/observer pacing clock. WisiCbrOutputWorker has a completely
    // separate physical clock in V172.
    std::chrono::steady_clock::time_point nextDeadline_ {};
    std::uint64_t pacingRemainder_ = 0;
    std::uint64_t observerLateReanchors_ = 0;
    std::uint64_t observerLateReanchorUs_ = 0;
    ObserverClockRecovery observerRecovery_;
    std::chrono::steady_clock::time_point lastUsefulArrival_{};
    bool haveUsefulArrival_=false;

    std::uint64_t usefulToken_ = 0;
    std::uint8_t nullContinuityCounter_ = 0;
    bool started_ = false;
    std::size_t lastDatagramUsefulPackets_ = 0;

    // Source media-rate measurement. A single stable reference PCR PID is used
    // only to estimate useful payload rate. PCR restamping itself is performed
    // independently for every PCR-bearing PID in the transport.
    std::uint64_t totalUsefulPackets_ = 0;
    bool haveReferencePcrPid_ = false;
    std::uint16_t referencePcrPid_ = 0;
    bool havePreviousSourcePcr_ = false;
    std::uint64_t previousSourcePcrTicks_ = 0;
    std::uint64_t previousSourcePcrPacketCount_ = 0;
    std::uint64_t mediaWindowTicks_ = 0;
    std::uint64_t mediaWindowPackets_ = 0;
    bool pcrTimingLocked_ = false;
    std::uint64_t sourcePayloadBitrate_ = 0;
    std::uint64_t sourceOverTargetWindows_ = 0;

    // Wall-clock fallback for malformed/no-PCR streams.
    bool arrivalWindowStarted_ = false;
    std::chrono::steady_clock::time_point arrivalWindowStart_ {};
    std::uint64_t arrivalWindowPackets_ = 0;
    std::uint64_t arrivalPayloadBitrate_ = 0;

    // Useful-packet reservoir controller. It only decides real-vs-NULL slots;
    // the configured physical transport bitrate is never modified.
    std::uint64_t usefulPaceBitrate_ = 0;
    std::chrono::steady_clock::time_point lastControllerUpdate_ {};

    // Output PCR clocks. Every PCR PID has its own anchor so SPTS and MPTS are
    // both supported. Legacy mode restamps PCR to output slot phase; Source-PCR
    // mode preserves provider PCR and keeps media timestamps in one clock domain.
    std::uint64_t outputSlotCounter_ = 0;
    std::array<OutputPcrState, kPidCount> outputPcrStates_ {};
    std::uint64_t pcrRewriteCount_ = 0;
    std::uint64_t pcrPidCount_ = 0;
    std::uint64_t clockOnlyPcrPackets_ = 0;
    std::uint64_t observerEarlyPcrSlots_ = 0, observerFreshDeadlineLoans_ = 0;
    std::uint64_t lastOutputReferencePcrSlot_ = 0;
    std::uint8_t lastReferencePayloadCc_ = 0;
    bool haveOutputReferencePcr_ = false;
    bool haveReferencePayloadCc_ = false;
};

static_assert(CbrTsPacer::decodeTargetBitrate(6000699ULL) == 6000000ULL);
static_assert(CbrTsPacer::startupBufferMilliseconds(6000699ULL) == 0ULL);
static_assert(!CbrTsPacer::sourcePllEncodedTargetBitrate(6000699ULL));
static_assert(CbrTsPacer::decodeTargetBitrate(6000799ULL) == 6000000ULL);
static_assert(CbrTsPacer::startupBufferMilliseconds(6000799ULL) == 0ULL);
static_assert(CbrTsPacer::sourcePllEncodedTargetBitrate(6000799ULL));
static_assert(CbrTsPacer::startupBufferMilliseconds(6000700ULL) == 500ULL);
static_assert(CbrTsPacer::startupBufferMilliseconds(6000800ULL) == 500ULL);
static_assert(CbrTsPacer::startupBufferMilliseconds(6000777ULL) == 3000ULL);

} // namespace dvbstreamer5::media::mpegts
