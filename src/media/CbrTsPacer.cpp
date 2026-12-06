#include "media/CbrTsPacer.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace dvbstreamer5::media::mpegts {
namespace {

constexpr std::uint64_t kNanosecondsPerSecond = 1000000000ULL;
constexpr std::uint64_t kPcrClockHz = 27000000ULL;
constexpr std::uint64_t kPcrWrapTicks = (1ULL << 33U) * 300ULL;
constexpr std::uint64_t kDatagramBits =
    kPacketsPerCbrDatagram * kPacketSize * 8ULL;
constexpr std::uint64_t kPacketBits = kPacketSize * 8ULL;

// Source-rate estimation stays separate from the physical UDP sender clock.
// A half-second PCR window locks quickly enough for network/HLS starts while
// averaging normal encoder PCR cadence jitter.
constexpr std::uint64_t kMediaRateWindowTicks = kPcrClockHz / 2ULL;
constexpr auto kArrivalRateWindow = std::chrono::seconds(1);
constexpr auto kControllerInterval = std::chrono::milliseconds(250);
constexpr std::uint64_t kReservoirTargetMs = 1200ULL;
constexpr long double kMaximumReservoirCorrection = 0.03L; // legacy fixed-CBR only
constexpr std::uint64_t kControllerStepDivisor = 400ULL;   // legacy fixed-CBR only

} // namespace

CbrTsPacer::CbrTsPacer(std::uint64_t targetBitrate, bool sourceTimelinePacing,
                       bool smoothOutputPcr, bool adaptiveObserverTimeline,
                       bool observerPcrSmoothing, bool observerDeadlineScheduling,
                       bool observerNativeDtsGuard,
                       bool observerAdaptiveReserve, bool copyEarlyTimeline)
    : sourcePllMode_(sourcePllEncodedTargetBitrate(targetBitrate)),
      sourceTimelinePacing_(sourceTimelinePacing && sourcePllMode_ &&
          startupBufferMilliseconds(targetBitrate) != 0),
      outputPcrSmoothing_(smoothOutputPcr && sourceTimelinePacing_),
      adaptiveObserverTimeline_(adaptiveObserverTimeline && sourcePllMode_ &&
          !sourceTimelinePacing_ && targetBitrate % 1000ULL != 809ULL),
      copyEarlyTimeline_(copyEarlyTimeline && adaptiveObserverTimeline_ && !observerPcrSmoothing),
      observerPcrSmoothing_(observerPcrSmoothing && adaptiveObserverTimeline_ &&
          !outputPcrSmoothing_),
      observerDeadlineScheduling_(observerDeadlineScheduling && observerPcrSmoothing_),
      observerNativeDtsGuard_(observerNativeDtsGuard && observerDeadlineScheduling_),
      observerAdaptiveReserve_(observerAdaptiveReserve && observerNativeDtsGuard_),
      wisiReservoirAssist_(targetBitrate % 1000ULL == 809ULL),
      targetBitrate_(std::clamp(
          decodeTargetBitrate(targetBitrate), kMinimumBitrate, kMaximumBitrate)) {
    if (decodeTargetBitrate(targetBitrate) == 0) {
        throw std::invalid_argument("WISI CBR transport bitrate must be greater than zero");
    }
}

bool CbrTsPacer::canEnqueue(const Packet& packet) const noexcept {
    if (packet[0] != kSyncByte) return false;
    if (isNullPacket(packet)) return true;
    return (queuedPackets_.size() + 1U) * kPacketSize <= kMaximumQueuedBytes;
}

bool CbrTsPacer::enqueue(const Packet& packet) {
    return enqueueAt(packet, std::chrono::steady_clock::now());
}

bool CbrTsPacer::enqueueAt(
    const Packet& packet,
    std::chrono::steady_clock::time_point arrivalTime) {
    if (packet[0] != kSyncByte) return false;

    // Source NULL packets are not part of the useful media reservoir. The
    // output remultiplexer regenerates the complete NULL budget on the fixed
    // transport clock.
    if (isNullPacket(packet)) return true;
    if (!canEnqueue(packet)) return false;

    queuedPackets_.push_back(packet);
    if (observerDeadlineScheduling_ && (!observerPcrClock_.guardTripped() || observerNativeDtsGuard_))
        observerAudioPriority_.enqueue(packet, totalUsefulPackets_);
    ++totalUsefulPackets_;
    observeArrival(arrivalTime);
    lastUsefulArrival_=arrivalTime;haveUsefulArrival_=true;
    observeSourcePcr(packet);

    if (!started_) {
        started_ = true;
        nextDeadline_ = arrivalTime;
        lastControllerUpdate_ = arrivalTime;
    }
    return true;
}

bool CbrTsPacer::emitDatagram(
    std::chrono::steady_clock::time_point now,
    CbrDatagram& datagram) {
    if (!started_) return false;

    updateUsefulPace(now);

    // Copy observer cold-start: activate on a continuous queued PCR
    // bracket before the averaged-rate loop can accumulate half a second
    // of phase error. A short worker startup reservoir provides lookahead;
    // no-PCR/malformed sources retain the original 500-ms fallback.
    // Transcoded observers retain their original activation condition.
    if (adaptiveObserverTimeline_ && !observerTimelineActive_) {
        const bool early = copyEarlyTimeline_ &&
            sourceSchedule_.hasContinuousLookahead(emittedUsefulPackets_, 80ULL * 27000ULL);
        const bool legacy = sourcePayloadBitrate_ > 0 && bufferedMediaMilliseconds() >= 500ULL &&
            sourceSchedule_.hasLookahead(emittedUsefulPackets_);
        if (early || legacy) observerTimelineActive_ = true;
    }

    std::uint64_t pace = usefulPaceBitrate_;
    if (pace == 0) {
        const std::uint64_t measured = sourcePayloadBitrate_ > 0
            ? sourcePayloadBitrate_
            : arrivalPayloadBitrate_;
        // Before the first PCR-rate window is available, start conservatively.
        pace = measured > 0
            ? (std::min)(measured, targetBitrate_)
            : (targetBitrate_ * 3ULL) / 4ULL;
    }
    pace = (std::max<std::uint64_t>)(1ULL, (std::min)(pace, targetBitrate_));

    sampleObserverReservoir();
    lastDatagramUsefulPackets_ = 0;
    for (Packet& packet : datagram) {
        // V654: retire already transmitted audio at its original FIFO
        // position without spending a physical TS slot. The logical index
        // remains in the ORIGINAL PCR schedule's coordinate system.
        if (observerDeadlineScheduling_) {
            while (!queuedPackets_.empty() && queuedPackets_.front()[0] == 0) {
                queuedPackets_.pop_front();
                ++emittedUsefulPackets_;
            }
            observerAudioPriority_.retireBefore(emittedUsefulPackets_);
        }
        // V662: one second of drained FIFO, not an arbitrary phase error,
        // authorizes recovery. Preserve physical CBR, no invented PCR.
        if (observerNativeDtsGuard_ && observerTimelineActive_) {
            if (queuedPackets_.empty()) {
                if (observerPcrClock_.active() && !observerDeadlineUnsafe_ &&
                    ++observerEmptySlots_ >= (targetBitrate_ + 1503ULL) / 1504ULL &&
                    observerPcrClock_.suspendForOutage()) {
                    ++observerOutages_;
                    observerRetryUsed_ = false;
                    beginObserverRefill(false);
                }
                if (observerRefill_) observerRefillStart_ = 0;
            } else {
                observerEmptySlots_ = 0;
                if (observerRefill_) {
                    if (!observerRefillStart_) observerRefillStart_ = outputSlotCounter_;
                    // V663: restore the pre-outage reservoir, not just one
                    // short bracket. At most five seconds of physical slots;
                    // preserve CBR and all queued payload during the wait.
                    const auto refillSlots = (targetBitrate_ * 5ULL + 1503ULL) / 1504ULL;
                    const bool enough = queuedBytes() >= observerRefillTargetBytes_ &&
                        sourceSchedule_.hasLookahead(emittedUsefulPackets_) &&
                        observerPcrLookahead_.size() >= 3;
                    if (!enough && outputSlotCounter_ - observerRefillStart_ < refillSlots) {
                        makeNullPacket(packet);
                        ++outputSlotCounter_;
                        continue;
                    }
                    observerRefill_ = false;
                    observerRefillReadyBytes_ = queuedBytes();
                    if (!enough) ++observerRefillTimeouts_;
                    sourceSchedule_.restartOutputAnchor();
                }
            }
        }
        // V515 opt-in: the original PCR is carried once per encoded video AU.
        // A 150-KiB P-frame takes ~154 ms at 8 Mbit/s, so a nominal 40-ms
        // source-PCR interval can leave WISI without a PCR for >100 ms.
        // While media is queued, insert a pure adaptation-only PCR at most
        // once per 20 ms on the reference PID. Never pop or edit a useful
        // source packet; output remains exactly 7 TS packets per datagram.
        // The adaptation-only packet repeats the last *payload* CC.
        if (outputPcrSmoothing_ && haveReferencePcrPid_ &&
            haveOutputReferencePcr_ && haveReferencePayloadCc_ &&
            !queuedPackets_.empty() &&
            CbrOutputPcrSmoothingPolicy::due(
                outputSlotCounter_, lastOutputReferencePcrSlot_,
                targetBitrate_)) {
            const auto& clock = outputPcrStates_[referencePcrPid_];
            if (clock.anchored && outputSlotCounter_ >= clock.outputAnchorSlot) {
                const auto pcr = CbrOutputPcrSmoothingPolicy::outputPcr(
                    clock.sourceAnchorTicks,
                    outputSlotCounter_ - clock.outputAnchorSlot,
                    targetBitrate_);
                CbrOutputPcrSmoothingPolicy::makeClockOnly(
                    packet, referencePcrPid_, lastReferencePayloadCc_, pcr);
                lastOutputReferencePcrSlot_ = outputSlotCounter_;
                ++clockOnlyPcrPackets_;
                ++outputSlotCounter_;
                continue;
            }
        }
        const bool scheduled = (sourceTimelinePacing_ || observerTimelineActive_) &&
            sourceSchedule_.ready();
        bool emitUseful = false;
        bool prefetched = false;
        if (scheduled) {
            // V653: only the selected transcoded observer with a valid
            // output clock anticipates short PES bursts. A latched guard
            // returns to the unchanged V651 useful-packet schedule.
            emitUseful = !queuedPackets_.empty() && sourceSchedule_.due(
                emittedUsefulPackets_, outputSlotCounter_, targetBitrate_,
                observerPcrSmoothing_ && observerPcrClock_.active(), &prefetched,
                observerDeadlineScheduling_);
            if (observerDeadlineScheduling_ && prefetched && emitUseful &&
                packetPid(queuedPackets_.front()) == referencePcrPid_) {
                std::uint64_t sourcePcr = 0;
                bool reset = false;
                if (readPcr(queuedPackets_.front(), sourcePcr, reset) &&
                    (reset || !observerPcrClock_.permitsEarlyOriginal(
                        outputSlotCounter_, targetBitrate_, sourcePcr))) {
                    emitUseful = false;
                    prefetched = false;
                }
            }
        } else {
            usefulToken_ += pace;
            if (!queuedPackets_.empty() && usefulToken_ >= targetBitrate_) {
                usefulToken_ -= targetBitrate_;
                emitUseful = true;
            }
        }

        // V652: optional PCR-only packets share the same physical slots.
        // Prefer a NULL slot, but reserve a slot when due and the measured
        // media rate and queue leave room for <=75.2 kbit/s extra overhead.
        // Do not consume a source packet or alter the V651 due() schedule.
        const bool regularPcrDue = CbrOutputPcrSmoothingPolicy::due(outputSlotCounter_,
            lastOutputReferencePcrSlot_, targetBitrate_);
        // V664: spend an idle slot at 15..20 ms ahead of a large native
        // bracket, never displace useful media, urgent audio or debt repayment.
        const bool earlyPcr = observerNativeDtsGuard_ && observerPcrClock_.active() &&
            !regularPcrDue && !emitUseful && !observerReserve_.debt() &&
            !observerDeadlineUnsafe_ && haveOutputReferencePcr_ &&
            outputSlotCounter_ > lastOutputReferencePcrSlot_ &&
            static_cast<unsigned __int128>(outputSlotCounter_ - lastOutputReferencePcrSlot_) *
                1504000ULL >= static_cast<unsigned __int128>(targetBitrate_) * 15ULL &&
            largeNativeBracketAhead() &&
            observerAudioPriority_.choose(emittedUsefulPackets_,
                observerPcrClock_.predict(outputSlotCounter_, targetBitrate_), targetBitrate_)
                == ObserverAudioPriority::kNone;
        if (observerPcrSmoothing_ && observerTimelineActive_ && scheduled &&
            observerPcrClock_.active() && haveReferencePayloadCc_ &&
            haveOutputReferencePcr_ && (regularPcrDue || earlyPcr)) {
            std::uint64_t headTicks = 0;
            bool headReset = false;
            const bool realPcrDue = emitUseful &&
                packetPid(queuedPackets_.front()) == referencePcrPid_ &&
                readPcr(queuedPackets_.front(), headTicks, headReset);
            if (!realPcrDue) {
                const bool rateReserve = sourcePayloadBitrate_ > 0 &&
                    targetBitrate_ > ObserverPcrClock::kExtraBitrate &&
                    sourcePayloadBitrate_ <= targetBitrate_ - ObserverPcrClock::kExtraBitrate;
                const bool queueReserve = queuedBytes() < 7U * 1024U * 1024U;
                const bool reserveSlot = rateReserve && queueReserve;
                // V661: high short-window source rate is not a veto for
                // the bounded adaptive loan. Project the additional slots
                // against V660's fresh PES and queued deadline checks.
                bool adaptiveSlot = false, freshDeadlineLoan = false;
                if (emitUseful && !reserveSlot && observerAdaptiveReserve_ &&
                    !observerDeadlineUnsafe_) {
                    using Block = ObserverPcrReserve::Block;
                    reservePeakEstimate_ = (std::max)(reservePeakEstimate_, sourcePayloadBitrate_);
                    const auto now = observerPcrClock_.predict(outputSlotCounter_, targetBitrate_);
                    const bool recentSafe =
                        observerPesDeadline_.recentAudioSafe(now, ObserverPcrReserve::kMinLeadUs) &&
                        observerPesDeadline_.recentVideoSafe(now, ObserverPcrReserve::kMinLeadUs);
                    const auto plan = observerReserve_.plan(sourcePayloadBitrate_, targetBitrate_,
                        queuedBytes(), [&](std::uint64_t extra) {
                            const auto projected = observerPcrClock_.predict(
                                outputSlotCounter_ + extra - 1, targetBitrate_);
                            const auto next = observerPcrClock_.predict(
                                outputSlotCounter_ + extra, targetBitrate_);
                            // A stale completed PES need not veto a loan
                            // when complete current queued deadlines prove
                            // a stronger 100-ms margin (legacy proof 50 ms).
                            const auto lead = recentSafe ? 50000ULL : 100000ULL;
                            const bool fits =
                                observerAudioPriority_.reserveFits(emittedUsefulPackets_, projected, targetBitrate_, lead) &&
                                nativeDtsFits(emittedUsefulPackets_, next, lead) &&
                                reserveVideoFits(projected, lead);
                            freshDeadlineLoan = fits && !recentSafe;
                            return fits;
                        });
                    reserveLimit_ = plan.limit;
                    if (plan.block == Block::Rate) ++reserveRateBlocked_;
                    else if (plan.block == Block::Queue) ++reserveQueueBlocked_;
                    else if (plan.block == Block::Credit) ++reserveCreditBlocked_;
                    else if (plan.block == Block::Deadline) ++reserveDtsBlocked_;
                    else adaptiveSlot = true;
                }
                const bool dtsFits = observerNativeDtsGuard_ && !observerDeadlineUnsafe_ &&
                    nativeDtsFits(emittedUsefulPackets_,
                        observerPcrClock_.predict(outputSlotCounter_, targetBitrate_));
                if ((!emitUseful || reserveSlot || adaptiveSlot) && !observerPcrLookahead_.empty() &&
                    !observerDeadlineUnsafe_ &&
                    observerPcrClock_.canInsert(outputSlotCounter_, targetBitrate_,
                        observerPcrLookahead_.front().ticks,
                        observerPcrLookahead_.front().discontinuity, dtsFits)) {
                    CbrOutputPcrSmoothingPolicy::makeClockOnly(packet, referencePcrPid_,
                        lastReferencePayloadCc_,
                        observerPcrClock_.predict(outputSlotCounter_, targetBitrate_));
                    noteObserverPcr();
                    if (earlyPcr) ++observerEarlyPcrSlots_;
                    if (adaptiveSlot) {
                        observerReserve_.borrow(reserveLimit_);
                        if (freshDeadlineLoan) ++observerFreshDeadlineLoans_;
                        if (sourcePayloadBitrate_ > targetBitrate_ &&
                            sourcePayloadBitrate_ - targetBitrate_ > ObserverPcrReserve::kExtraRate)
                            ++reserveRateBypassed_;
                    }
                    ++clockOnlyPcrPackets_;
                    ++outputSlotCounter_;
                    continue;
                }
                if (regularPcrDue) {
                ++observerPcrDeferredSlots_;
                // V657: classify the first failed prerequisite in exactly
                // the same order as the insertion predicate; telemetry only.
                if (emitUseful && !reserveSlot && !adaptiveSlot) {
                    ++observerDeferredBudget_;
                    if (!rateReserve) ++observerDeferredRate_;
                    else if (!queueReserve) ++observerDeferredQueue_;
                }
                else if (observerPcrLookahead_.empty()) {
                    ++observerDeferredAnchor_;
                    if (observerRecoveries_ && !observerOutagePending_) {
                        observerLastStarvedSlot_ = outputSlotCounter_;
                        observerStarvedSinceRecovery_ = true;
                    }
                }
                else if (observerDeadlineUnsafe_) ++observerDeferredUnsafe_;
                else ++observerDeferredClock_;
                }
            }
        }

        // PCR insertion above has first priority. Real due reference PCR
        // also wins. Otherwise an urgent queued MP3/AAC packet may use this
        // slot, even when the video FIFO head is not due. Only the first
        // eligible packet of the audio PID can move. Never move a reference
        // PID packet. A tombstone preserves source indexing and is skipped
        // on the normal FIFO path, including after a guard trips.
        std::uint64_t audioClock = 0;
        const bool primaryAudioClock = observerPcrClock_.active() && !observerDeadlineUnsafe_;
        const bool fallbackAudioClock = observerNativeDtsGuard_ &&
            observerPcrClock_.guardTripped() && !observerOutagePending_ && trustedFallbackPcr(audioClock);
        if (primaryAudioClock)
            audioClock = observerPcrClock_.predict(outputSlotCounter_, targetBitrate_);
        if (observerDeadlineScheduling_ && observerTimelineActive_ &&
            (primaryAudioClock || fallbackAudioClock) && scheduled && !queuedPackets_.empty()) {
            std::uint64_t headTicks = 0;
            bool headReset = false;
            const bool realPcrDue = emitUseful &&
                packetPid(queuedPackets_.front()) == referencePcrPid_ &&
                readPcr(queuedPackets_.front(), headTicks, headReset);
            if (!realPcrDue) {
                const auto idx = observerAudioPriority_.choose(emittedUsefulPackets_,
                    audioClock, targetBitrate_);
                if (idx != ObserverAudioPriority::kNone && idx > emittedUsefulPackets_) {
                    const auto distance = idx - emittedUsefulPackets_;
                    if (distance < queuedPackets_.size()) {
                        auto& candidate = queuedPackets_[static_cast<std::size_t>(distance)];
                        if (candidate[0] == kSyncByte && packetPid(candidate) != referencePcrPid_) {
                            packet = candidate;
                            candidate[0] = 0;
                            observerAudioPriority_.emittedEarly(idx);
                            ++observerAudioPriorityPackets_;
                            observerAudioPriorityMaxDistance_ = (std::max)(
                                observerAudioPriorityMaxDistance_, distance);
                            if (fallbackAudioClock) ++observerFallbackAudioPackets_;
                            else observeDeadlinePacket(packet, audioClock);
                            ++lastDatagramUsefulPackets_;
                            ++outputSlotCounter_;
                            continue;
                        }
                    }
                }
            }
        }
        if (emitUseful) {
            packet = queuedPackets_.front();
            queuedPackets_.pop_front();
            ++emittedUsefulPackets_;
            if (prefetched) ++observerPrefetchedPackets_;
            restampPcr(packet, outputSlotCounter_);
            if ((outputPcrSmoothing_ || observerPcrSmoothing_) && haveReferencePcrPid_ &&
                packetPid(packet) == referencePcrPid_) {
                if ((packet[3] & 0x10U) != 0) {
                    lastReferencePayloadCc_ = packet[3] & 0x0fU;
                    haveReferencePayloadCc_ = true;
                }
                std::uint64_t pcrTicks = 0;
                bool discontinuity = false;
                if (readPcr(packet, pcrTicks, discontinuity)) {
                    if (observerPcrSmoothing_) {
                        const auto originalIndex = emittedUsefulPackets_ - 1ULL;
                        const bool fit = observerNativeDtsGuard_ && !observerDeadlineUnsafe_ &&
                            nativeDtsFits(originalIndex,
                                observerPcrClock_.predict(outputSlotCounter_, targetBitrate_));
                        const auto bracketBytes = observerPcrLookahead_.size() >= 2 &&
                            observerPcrLookahead_[0].index == originalIndex &&
                            observerPcrLookahead_[1].index > originalIndex
                                ? (observerPcrLookahead_[1].index-originalIndex)*188ULL : 0ULL;
                        // Check the complete bracket before popping the head.
                        const bool recovering = observerOutagePending_ &&
                            observerPcrClock_.guardTripped();
                        const bool native = recovering &&
                            ObserverNativeDtsGuard::nativeVideo(packet, pcrTicks);
                        const bool recovered = recovering && !observerOutageFirstPcr_ &&
                            outageRecoveryFits(packet, pcrTicks, originalIndex) &&
                            observerPcrClock_.recoverAfterOutage(pcrTicks, outputSlotCounter_, true);
                        if (recovering) {
                            if (observerOutageFirstPcr_) {
                                observerPcrClock_.noteOutageReturn(pcrTicks, outputSlotCounter_, targetBitrate_);
                                packet[5] |= 0x80U;
                                observerOutageFirstPcr_ = false;
                            }
                            observerRecoveryAnchorValid_ = native && !discontinuity;
                            observerRecoveryPcr_ = pcrTicks;
                            observerRecoverySlot_ = outputSlotCounter_;
                        }
                        if (recovered) {
                            ++observerRecoveries_;
                            observerLastRecoverySlot_ = outputSlotCounter_;
                            observerStarvedSinceRecovery_ = false;
                            observerOutagePending_ = false;
                            observerDeadlineUnsafe_ = observerFallbackAnchorValid_ = false;
                            observerPesDeadline_.resetOpen();
                        }
                        if (!observerPcrLookahead_.empty()) observerPcrLookahead_.pop_front();
                        if (observerTimelineActive_ && !observerPcrClock_.guardTripped() && !recovered) {
                            const auto result = observerPcrClock_.observe(pcrTicks,
                                outputSlotCounter_, targetBitrate_, discontinuity,
                                fit, observerDeadlineUnsafe_);
                            if (discontinuity || result.guard) observerPesDeadline_.resetOpen();
                            if (discontinuity) observerDeadlineUnsafe_ = false;
                            if (result.guard) {
                                // Explicitly signal the return to original PCR
                                // rather than silently jumping the receiver STC.
                                packet[5] |= 0x80U;
                                if (observerNativeDtsGuard_) {
                                    observerGuardHeadTsBytes_ = bracketBytes;
                                    if (observerPcrClock_.lastPhaseTicks() >
                                        static_cast<std::int64_t>(ObserverPcrClock::kMaxPhaseTicks) && !fit)
                                        ++observerDtsRejectedPhases_;
                                    // An ordinary guard remains latched. Only
                                    // the specific recovered-outage starvation
                                    // pattern may spend its single retry.
                                    if (!fit && !discontinuity &&
                                        observerPcrClock_.allowReservoirRetry(
                                            observerReservoirRetryEligible(observerDeadlineUnsafe_))) {
                                        observerRetryUsed_ = true;
                                        ++observerReservoirRetries_;
                                        beginObserverRefill(true);
                                    }
                                } else observerPcrLookahead_.clear();
                            } else if (result.ticks != pcrTicks) {
                                writePcr(packet, result.ticks);
                            }
                        }
                        if (observerNativeDtsGuard_ && observerPcrClock_.guardTripped()) {
                            observerFallbackPcr_ = pcrTicks;
                            observerFallbackSlot_ = outputSlotCounter_;
                            // Don't extrapolate from the discontinuity emitted
                            // at the guard transition or an original reset.
                            observerFallbackAnchorValid_ = (packet[5] & 0x80U) == 0;
                        }
                        noteObserverPcr();
                    } else {
                        lastOutputReferencePcrSlot_ = outputSlotCounter_;
                        haveOutputReferencePcr_ = true;
                    }
                }
            }
            if (observerPcrSmoothing_ && observerPcrClock_.active()) {
                observeDeadlinePacket(packet,
                    observerPcrClock_.predict(outputSlotCounter_, targetBitrate_));
            }
            ++lastDatagramUsefulPackets_;
        } else {
            // Do not accumulate unlimited useful entitlement while an input is
            // temporarily empty. Recovery must remain smooth rather than turn
            // into a full-rate burst of real packets.
            if (!scheduled && queuedPackets_.empty() && usefulToken_ >= targetBitrate_) {
                usefulToken_ = targetBitrate_ - 1ULL;
            }
            makeNullPacket(packet);
            if (observerAdaptiveReserve_ && observerPcrClock_.active())
                observerReserve_.repay(!queuedPackets_.empty());
        }
        ++outputSlotCounter_;
    }

    // Retain the PCR bracket of the next packet, not hours of already emitted
    // anchors when the observer has not needed to activate precise pacing.
    if (adaptiveObserverTimeline_) sourceSchedule_.discardBefore(emittedUsefulPackets_);
    return true;
}

bool CbrTsPacer::nextDatagram(
    std::chrono::steady_clock::time_point now,
    CbrDatagram& datagram) {
    if (!started_ || now < nextDeadline_) return false;

    // Compatibility clock for non-UDP-CBR observers. The real WISI UDP sender
    // owns a separate physical transport clock.
    // V10.8.378: a normal scheduler wake-up can be one or several datagrams
    // late. Reanchoring on every such wake-up permanently loses transport
    // slots, slowly fills the Observed CBR queue, and eventually stops a tile.
    // Drain modest lateness on the original physical clock; only reanchor
    // after a real stall to avoid a large catch-up burst.
    constexpr auto kMaximumObserverCatchup = std::chrono::milliseconds(80);
    if (now - nextDeadline_ > kMaximumObserverCatchup) {
        ++observerLateReanchors_;
        observerLateReanchorUs_ += static_cast<std::uint64_t>(
            std::chrono::duration_cast<std::chrono::microseconds>(now - nextDeadline_).count());
        // V648: compensate only short observer source-PCR clock stalls.
        // Fixed PCR and the separate WISI physical sender retain their policy.
        if (sourcePllMode_) observerRecovery_.reanchor(
            std::chrono::duration_cast<std::chrono::nanoseconds>(now - nextDeadline_));
        nextDeadline_ = now;
        pacingRemainder_ = 0;
    }

    if (!emitDatagram(now, datagram)) return false;
    const auto previousDeadline = nextDeadline_;
    advanceDeadline();
    if (sourcePllMode_) {
        const auto nominal = std::chrono::duration_cast<std::chrono::nanoseconds>(
            nextDeadline_ - previousDeadline);
        const bool adaptive=observerRecovery_.adaptive();
        const bool debt=observerRecovery_.pending();
        const auto step=adaptive && debt
            ? observerRecovery_.adaptiveCorrection(nominal,now,copyRecoveryReady(now),
                !haveUsefulArrival_ || now-lastUsefulArrival_>std::chrono::seconds(2),
                bufferedMediaMilliseconds())
            : observerRecovery_.correction(nominal);
        nextDeadline_ -= std::chrono::duration_cast<std::chrono::steady_clock::duration>(step);
    }
    return true;
}

void CbrTsPacer::reanchorDeadline(
    std::chrono::steady_clock::time_point now) noexcept {
    observerRecovery_.reset();
    nextDeadline_ = now;
    pacingRemainder_ = 0;
}

bool CbrTsPacer::copyRecoveryReady(std::chrono::steady_clock::time_point now) const noexcept {
    return copyEarlyTimeline_ && observerTimelineActive_ && pcrTimingLocked_ &&
        haveUsefulArrival_ && now>=lastUsefulArrival_ &&
        now-lastUsefulArrival_<=std::chrono::milliseconds(250) &&
        bufferedMediaMilliseconds()>=150ULL &&
        sourceSchedule_.hasLookahead(emittedUsefulPackets_);
}

bool CbrTsPacer::started() const noexcept { return started_; }

bool CbrTsPacer::timingLocked() const noexcept { return pcrTimingLocked_; }

std::chrono::steady_clock::time_point CbrTsPacer::nextDeadline() const noexcept {
    return nextDeadline_;
}

std::uint64_t CbrTsPacer::targetBitrate() const noexcept { return targetBitrate_; }

std::uint64_t CbrTsPacer::sourcePayloadBitrate() const noexcept {
    if (sourcePayloadBitrate_ > 0) return sourcePayloadBitrate_;
    return arrivalPayloadBitrate_;
}

std::uint64_t CbrTsPacer::usefulPaceBitrate() const noexcept {
    return usefulPaceBitrate_;
}

std::size_t CbrTsPacer::queuedPackets() const noexcept { return queuedPackets_.size(); }

std::size_t CbrTsPacer::queuedBytes() const noexcept {
    return queuedPackets_.size() * kPacketSize;
}

std::uint64_t CbrTsPacer::bufferedMediaMilliseconds() const noexcept {
    const std::uint64_t rate = sourcePayloadBitrate_ > 0
        ? sourcePayloadBitrate_
        : arrivalPayloadBitrate_;
    if (rate == 0) return 0;
    const long double bits =
        static_cast<long double>(queuedPackets_.size()) *
        static_cast<long double>(kPacketBits);
    const long double ms = bits * 1000.0L / static_cast<long double>(rate);
    if (ms <= 0.0L) return 0;
    return static_cast<std::uint64_t>(ms);
}

std::uint64_t CbrTsPacer::sourceOverTargetWindows() const noexcept {
    return sourceOverTargetWindows_;
}

std::uint64_t CbrTsPacer::pcrRewriteCount() const noexcept {
    return pcrRewriteCount_;
}

std::uint64_t CbrTsPacer::pcrPidCount() const noexcept {
    return pcrPidCount_;
}

std::size_t CbrTsPacer::lastDatagramUsefulPackets() const noexcept {
    return lastDatagramUsefulPackets_;
}

std::uint64_t CbrTsPacer::outputSlots() const noexcept {
    return outputSlotCounter_;
}

std::size_t CbrTsPacer::readySegments() const noexcept {
    return queuedPackets_.empty() ? 0U : 1U;
}

std::uint64_t CbrTsPacer::insufficientTargetSegments() const noexcept {
    return sourceOverTargetWindows_;
}

bool CbrTsPacer::sourcePacketIsNull(const Packet& packet) noexcept {
    return isNullPacket(packet);
}

void CbrTsPacer::observeArrival(
    std::chrono::steady_clock::time_point now) noexcept {
    if (!arrivalWindowStarted_) {
        arrivalWindowStarted_ = true;
        arrivalWindowStart_ = now;
        arrivalWindowPackets_ = 1;
        return;
    }

    ++arrivalWindowPackets_;
    if (now - arrivalWindowStart_ < kArrivalRateWindow) return;

    const auto elapsedNs = std::chrono::duration_cast<std::chrono::nanoseconds>(
        now - arrivalWindowStart_).count();
    if (elapsedNs > 0) {
        const long double measured =
            static_cast<long double>(arrivalWindowPackets_) *
            static_cast<long double>(kPacketBits) *
            static_cast<long double>(kNanosecondsPerSecond) /
            static_cast<long double>(elapsedNs);
        if (measured > 0.0L &&
            measured <= static_cast<long double>(kMaximumBitrate)) {
            const std::uint64_t candidate = static_cast<std::uint64_t>(measured);
            if (arrivalPayloadBitrate_ == 0) {
                arrivalPayloadBitrate_ = candidate;
            } else {
                arrivalPayloadBitrate_ =
                    (arrivalPayloadBitrate_ * 7ULL + candidate) / 8ULL;
            }
        }
    }

    arrivalWindowStart_ = now;
    arrivalWindowPackets_ = 0;
}

bool CbrTsPacer::reserveVideoFits(std::uint64_t now, std::uint64_t minLeadUs) const noexcept {
    // nativeDtsFits covers the upcoming complete native bracket. Also
    // cover any remaining payload of the preceding, already open PES.
    if (observerPcrLookahead_.empty()) return false;
    const auto head = emittedUsefulPackets_;
    const auto first = observerPcrLookahead_.front().index;
    if (first < head || first - head >= queuedPackets_.size() ||
        first - head > 65536) return false;
    for (auto count = first - head; count > 0; --count) {
        const auto& p = queuedPackets_[static_cast<std::size_t>(count-1)];
        if (p[0] == kSyncByte && packetPid(p) == referencePcrPid_ && (p[3]&0x10U))
            return observerPesDeadline_.openVideoFits(now, count, targetBitrate_, minLeadUs);
    }
    return true;
}

bool CbrTsPacer::largeNativeBracketAhead() const noexcept {
    if (observerPcrLookahead_.size() < 2) return false;
    const auto& a = observerPcrLookahead_[0];
    const auto& b = observerPcrLookahead_[1];
    if (!a.nativeVideo || !b.nativeVideo || a.discontinuity || b.discontinuity ||
        a.index < emittedUsefulPackets_ || b.index <= a.index) return false;
    const auto step = ObserverNativeDtsGuard::delta(b.ticks, a.ticks);
    return step > 0 && step <= static_cast<std::int64_t>(ObserverNativeDtsGuard::kHz) &&
        (b.index-a.index)*1504000ULL >= targetBitrate_*150ULL;
}

bool CbrTsPacer::nativeDtsFits(std::uint64_t head, std::uint64_t now, std::uint64_t minLeadUs) const noexcept {
    if (observerPcrLookahead_.size() < 2) return false;
    const auto& first = observerPcrLookahead_[0];
    const auto& second = observerPcrLookahead_[1];
    if (!first.nativeVideo || !second.nativeVideo || first.discontinuity ||
        second.discontinuity || first.index < head || second.index <= first.index) return false;
    const auto step = ObserverNativeDtsGuard::delta(second.ticks, first.ticks);
    if (step <= 0 || step > static_cast<std::int64_t>(ObserverNativeDtsGuard::kHz)) return false;
    return ObserverNativeDtsGuard::fits(now, first.ticks, second.index-head, targetBitrate_, minLeadUs);
}

void CbrTsPacer::sampleObserverReservoir() noexcept {
    if (!observerNativeDtsGuard_ || !observerPcrClock_.active() ||
        observerOutagePending_ || observerDeadlineUnsafe_) return;
    const auto sampleSlots = (targetBitrate_ + 6015ULL) / 6016ULL;
    if (observerStableBytes_ && outputSlotCounter_ - observerSampleSlot_ < sampleSlots) return;
    observerSampleSlot_ = outputSlotCounter_;
    const auto bytes = static_cast<std::uint64_t>(queuedBytes());
    if (!bytes || (observerRecoveries_ && bytes < observerRefillTargetBytes_/2)) return;
    // Fast upward adaptation, slow downward decay: do not learn the
    // draining tail as the normal reservoir immediately before an outage.
    if (!observerStableBytes_) observerStableBytes_ = bytes;
    else if (bytes > observerStableBytes_)
        observerStableBytes_ += (bytes - observerStableBytes_ + 3)/4;
    else observerStableBytes_ -= (observerStableBytes_ - bytes)/32;
}

void CbrTsPacer::beginObserverRefill(bool retry) noexcept {
    const auto measured = sourcePayloadBitrate_ ? sourcePayloadBitrate_ : targetBitrate_;
    const auto useful = (std::min)(measured, targetBitrate_);
    // 1.5 s floor for PES jitter; 4.5 s target ceiling leaves margin
    // inside the 5 s wait. Hard memory cap below the 8 MiB FIFO limit.
    const auto floor = (std::min<std::uint64_t>)(4ULL*1024*1024, useful*3ULL/16ULL);
    const auto ceiling = (std::min<std::uint64_t>)(4ULL*1024*1024, useful*9ULL/16ULL);
    const auto learned = retry ? (std::max)(observerStableBytes_, observerRefillTargetBytes_)
                               : observerStableBytes_;
    observerRefillTargetBytes_ = (std::clamp)(learned, floor, ceiling);
    if (retry)
        observerRefillTargetBytes_ = (std::min<std::uint64_t>)(ceiling,
            observerRefillTargetBytes_ + useful/16ULL); // +500 ms once
    observerOutagePending_ = observerRefill_ = observerOutageFirstPcr_ = true;
    observerRefillStart_ = observerRefillReadyBytes_ = 0;
    observerRecoveryAnchorValid_ = observerFallbackAnchorValid_ = false;
    observerStarvedSinceRecovery_ = false;
    observerPesDeadline_.resetOpen();
}

bool CbrTsPacer::observerReservoirRetryEligible(bool deadlineUnsafe) const noexcept {
    if (!observerRecoveries_ || observerRetryUsed_ || observerOutagePending_ ||
        deadlineUnsafe || !observerStarvedSinceRecovery_ ||
        queuedBytes() >= observerRefillTargetBytes_/2) return false;
    const auto tenSeconds = targetBitrate_*10ULL/1504ULL;
    const auto tenMinutes = targetBitrate_*600ULL/1504ULL;
    return outputSlotCounter_ - observerLastStarvedSlot_ <= tenSeconds &&
           outputSlotCounter_ - observerLastRecoverySlot_ <= tenMinutes;
}

bool CbrTsPacer::outageRecoveryFits(const Packet& packet, std::uint64_t sourceTicks,
                                    std::uint64_t originalIndex) const noexcept {
    using G = ObserverNativeDtsGuard;
    if (!observerRecoveryAnchorValid_ ||
        queuedBytes() < observerRefillTargetBytes_/2 ||
        !G::nativeVideo(packet, sourceTicks) ||
        observerPcrLookahead_.size() < 2 ||
        observerPcrLookahead_[0].index != originalIndex ||
        !nativeDtsFits(originalIndex, sourceTicks)) return false;
    const auto step = G::delta(sourceTicks, observerRecoveryPcr_);
    const auto physical = static_cast<std::uint64_t>(
        static_cast<unsigned __int128>(outputSlotCounter_ - observerRecoverySlot_) *
        1504ULL * G::kHz / targetBitrate_);
    if (step <= 0 || step > static_cast<std::int64_t>(G::kHz/10) ||
        physical > G::kHz/5 ||
        std::abs(static_cast<std::int64_t>(physical) - step) >
            static_cast<std::int64_t>(G::kHz/10)) return false;
    const auto count = observerPcrLookahead_[1].index - originalIndex;
    // Current original already popped; check all remaining queued positions.
    if (count < 2 || count > 4096 || count - 1 > queuedPackets_.size()) return false;
    const auto period = targetBitrate_ * 20ULL / 1504000ULL;
    if (period < 2) return false;
    ObserverPesDeadline probe;
    probe.observe(packet, sourceTicks);
    bool audioProof = false;
    for (std::uint64_t i = 1; i < count; ++i) {
        const auto& q = queuedPackets_[static_cast<std::size_t>(i-1)];
        if (q[0] != kSyncByte) return false;
        const auto extra = (i + period - 2) / (period - 1) + 1;
        const auto ticks = static_cast<std::uint64_t>(
            static_cast<unsigned __int128>(i + extra) * 1504ULL * G::kHz / targetBitrate_);
        probe.observe(q, (sourceTicks + ticks) % G::kWrap);
        if (probe.packetLeadValid()) {
            if (probe.packetLeadUs() < 50000 || probe.packetLeadUs() > 1000000) return false;
            if ((q[1] & 0x40U) && packetPid(q) != referencePcrPid_) audioProof = true;
        }
    }
    return audioProof;
}

bool CbrTsPacer::trustedFallbackPcr(std::uint64_t& now) const noexcept {
    if (!observerFallbackAnchorValid_ || observerPcrLookahead_.empty() ||
        observerPcrLookahead_.front().discontinuity) return false;
    const auto elapsed = static_cast<std::uint64_t>(
        static_cast<unsigned __int128>(outputSlotCounter_-observerFallbackSlot_)*1504ULL*
        ObserverNativeDtsGuard::kHz/targetBitrate_);
    now = (observerFallbackPcr_+elapsed%ObserverNativeDtsGuard::kWrap)%ObserverNativeDtsGuard::kWrap;
    return ObserverNativeDtsGuard::fallbackTrusted(observerFallbackPcr_,
        observerPcrLookahead_.front().ticks, now, elapsed);
}

void CbrTsPacer::observeDeadlinePacket(const Packet& packet, std::uint64_t now) noexcept {
    observerPesDeadline_.observe(packet, now);
    if (observerNativeDtsGuard_ && observerPesDeadline_.packetLeadValid() &&
        (observerPesDeadline_.packetLeadUs() < 0 || observerPesDeadline_.packetLeadUs() > 1000000LL)) {
        ++observerDeadlineViolations_;
        // No synthetic PCR until a real reference can signal fallback.
        observerDeadlineUnsafe_ = true;
    }
}

void CbrTsPacer::noteObserverPcr() noexcept {
    if (haveOutputReferencePcr_) {
        observerPcrMaxGapSlots_ = (std::max)(observerPcrMaxGapSlots_,
            outputSlotCounter_ - lastOutputReferencePcrSlot_);
    }
    lastOutputReferencePcrSlot_ = outputSlotCounter_;
    haveOutputReferencePcr_ = true;
}

void CbrTsPacer::observeSourcePcr(const Packet& packet) noexcept {
    std::uint64_t pcrTicks = 0;
    bool discontinuity = false;
    if (!readPcr(packet, pcrTicks, discontinuity)) return;

    const std::uint16_t pid = packetPid(packet);
    if (!haveReferencePcrPid_) {
        haveReferencePcrPid_ = true;
        referencePcrPid_ = pid;
    } else if (pid != referencePcrPid_) {
        return;
    }

    if (observerPcrSmoothing_ && (!observerPcrClock_.guardTripped() || observerNativeDtsGuard_))
        observerPcrLookahead_.push_back({pcrTicks, totalUsefulPackets_-1ULL,
            discontinuity, observerNativeDtsGuard_ && ObserverNativeDtsGuard::nativeVideo(packet,pcrTicks)});
    if (sourceTimelinePacing_ || adaptiveObserverTimeline_)
        sourceSchedule_.observe(totalUsefulPackets_ - 1ULL, pcrTicks, discontinuity);

    if (!havePreviousSourcePcr_ || discontinuity) {
        previousSourcePcrTicks_ = pcrTicks;
        previousSourcePcrPacketCount_ = totalUsefulPackets_;
        havePreviousSourcePcr_ = true;
        mediaWindowTicks_ = 0;
        mediaWindowPackets_ = 0;
        return;
    }

    const std::uint64_t deltaTicks = pcrTicks >= previousSourcePcrTicks_
        ? pcrTicks - previousSourcePcrTicks_
        : (kPcrWrapTicks - previousSourcePcrTicks_) + pcrTicks;
    const std::uint64_t intervalPackets =
        totalUsefulPackets_ >= previousSourcePcrPacketCount_
            ? totalUsefulPackets_ - previousSourcePcrPacketCount_
            : 0ULL;

    const bool valid =
        intervalPackets > 0 &&
        deltaTicks >= (kPcrClockHz / 1000ULL) &&
        deltaTicks <= (kPcrClockHz * 10ULL);

    if (valid) {
        mediaWindowTicks_ += deltaTicks;
        mediaWindowPackets_ += intervalPackets;
        if (mediaWindowTicks_ >= kMediaRateWindowTicks) {
            const long double measured =
                static_cast<long double>(mediaWindowPackets_) *
                static_cast<long double>(kPacketBits) *
                static_cast<long double>(kPcrClockHz) /
                static_cast<long double>(mediaWindowTicks_);
            if (measured > 0.0L &&
                measured <= static_cast<long double>(kMaximumBitrate)) {
                const std::uint64_t candidate =
                    (std::max<std::uint64_t>)(1ULL,
                        static_cast<std::uint64_t>(measured));
                if (candidate > targetBitrate_) {
                    ++sourceOverTargetWindows_;
                }
                if (sourcePayloadBitrate_ == 0) {
                    sourcePayloadBitrate_ = candidate;
                } else if (sourcePllMode_) {
                    // V175 source-timeline mode: the PCR-derived useful rate is
                    // the media clock. Keep the estimator responsive enough to
                    // follow real VBR changes, but do not let queue depth alter
                    // media speed. A 3/4 EWMA removes single-window packet-count
                    // noise without introducing the very slow V174 phase chase.
                    sourcePayloadBitrate_ =
                        (sourcePayloadBitrate_ * 3ULL + candidate) / 4ULL;
                } else {
                    // Legacy fixed-CBR mode keeps the V172/V173 estimator.
                    sourcePayloadBitrate_ =
                        (sourcePayloadBitrate_ * 7ULL + candidate) / 8ULL;
                }
                pcrTimingLocked_ = true;
            }
            mediaWindowTicks_ = 0;
            mediaWindowPackets_ = 0;
        }
    } else {
        mediaWindowTicks_ = 0;
        mediaWindowPackets_ = 0;
    }

    previousSourcePcrTicks_ = pcrTicks;
    previousSourcePcrPacketCount_ = totalUsefulPackets_;
}

void CbrTsPacer::updateUsefulPace(
    std::chrono::steady_clock::time_point now) noexcept {
    if (lastControllerUpdate_ != std::chrono::steady_clock::time_point{} &&
        now - lastControllerUpdate_ < kControllerInterval) {
        return;
    }
    lastControllerUpdate_ = now;

    std::uint64_t base = sourcePayloadBitrate_ > 0
        ? sourcePayloadBitrate_
        : arrivalPayloadBitrate_;
    if (base == 0) return;
    base = (std::min)(base, targetBitrate_);

    if (sourcePllMode_ && sourcePayloadBitrate_ > 0) {
        // V175: source-PCR timeline mode. This is the key behavioural change.
        // The useful media rate is derived only from source PCR elapsed time and
        // useful-packet count. Queue fill level must never accelerate or slow the
        // media clock; the fixed physical CBR sender simply fills all remaining
        // transport slots with NULL packets.
        if (wisiReservoirAssist_) {
            // WISI-only A/B: protect against a PCR-rate estimate running
            // slightly ahead of the bursty transcoder output. Max -2%.
            // Physical UDP CBR and PCR/PTS/DTS values remain unchanged.
            const std::uint64_t targetPackets =
                (std::max<std::uint64_t>)(64ULL,
                    base * 1500ULL / (kPacketBits * 1000ULL));
            const std::uint64_t buffered = queuedPackets_.size();
            const std::uint64_t deficit = buffered < targetPackets
                ? targetPackets - buffered : 0ULL;
            const std::uint64_t correction = (std::min<std::uint64_t>)(
                20000ULL, deficit * 20000ULL / targetPackets);
            usefulPaceBitrate_ = base * (1000000ULL - correction) / 1000000ULL;
        } else {
            usefulPaceBitrate_ = base;
        }
        return;
    }

    // Legacy fixed-CBR path retained byte-for-byte in behaviour for streams that
    // do not opt into source-timeline mode.
    const long double targetPacketsExact =
        static_cast<long double>(base) *
        static_cast<long double>(kReservoirTargetMs) /
        (static_cast<long double>(kPacketBits) * 1000.0L);
    const std::uint64_t targetPackets =
        (std::max<std::uint64_t>)(64ULL,
            static_cast<std::uint64_t>(targetPacketsExact));

    const long double error =
        static_cast<long double>(queuedPackets_.size()) -
        static_cast<long double>(targetPackets);
    long double correction = error /
        static_cast<long double>(targetPackets) *
        kMaximumReservoirCorrection;
    correction = (std::max)(-kMaximumReservoirCorrection,
        (std::min)(kMaximumReservoirCorrection, correction));

    long double desiredLd =
        static_cast<long double>(base) * (1.0L + correction);
    desiredLd = (std::max)(1.0L,
        (std::min)(desiredLd, static_cast<long double>(targetBitrate_)));
    const std::uint64_t desired = static_cast<std::uint64_t>(desiredLd);

    if (usefulPaceBitrate_ == 0) {
        usefulPaceBitrate_ = desired;
        return;
    }

    const std::uint64_t maximumStep =
        (std::max<std::uint64_t>)(500ULL, base / kControllerStepDivisor);
    if (desired > usefulPaceBitrate_) {
        usefulPaceBitrate_ +=
            (std::min)(maximumStep, desired - usefulPaceBitrate_);
    } else if (desired < usefulPaceBitrate_) {
        usefulPaceBitrate_ -=
            (std::min)(maximumStep, usefulPaceBitrate_ - desired);
    }
    usefulPaceBitrate_ = (std::min)(usefulPaceBitrate_, targetBitrate_);
}

bool CbrTsPacer::restampPcr(
    Packet& packet,
    std::uint64_t outputSlot) noexcept {
    std::uint64_t sourceTicks = 0;
    bool discontinuity = false;
    if (!readPcr(packet, sourceTicks, discontinuity)) return false;

    const std::uint16_t pid = packetPid(packet);
    if (pid >= outputPcrStates_.size()) return false;
    OutputPcrState& state = outputPcrStates_[pid];

    if (!state.anchored || discontinuity) {
        if (!state.anchored) ++pcrPidCount_;
        state.anchored = true;
        state.sourceAnchorTicks = sourceTicks;
        state.outputAnchorSlot = outputSlot;
        state.previousSourceTicks = sourceTicks;
        state.sourceElapsedTicks = 0;
        state.filteredPhaseTicks = 0;
        state.previousOutputDeltaTicks = 0;
        ++pcrRewriteCount_;
        return true;
    }

    if (sourcePllMode_ && !outputPcrSmoothing_) {
        // V175 source-PCR timeline mode deliberately preserves every provider
        // PCR value. PTS/DTS are already preserved, so all media timestamps stay
        // in one source clock domain. Correct physical arrival timing is achieved
        // by pacing useful packets from the source-PCR-derived useful rate above;
        // PCR is no longer forced onto the unrelated output-slot phase.
        state.previousSourceTicks = sourceTicks;
        ++pcrRewriteCount_;
        return true;
    }

    const std::uint64_t deltaSlots = outputSlot >= state.outputAnchorSlot
        ? outputSlot - state.outputAnchorSlot
        : 0ULL;
    const unsigned __int128 numerator =
        static_cast<unsigned __int128>(deltaSlots) *
        static_cast<unsigned __int128>(kPacketBits) *
        static_cast<unsigned __int128>(kPcrClockHz);
    const std::uint64_t nominalDeltaTicks =
        static_cast<std::uint64_t>(numerator / targetBitrate_);

    const std::uint64_t rewritten =
        (state.sourceAnchorTicks + nominalDeltaTicks) % kPcrWrapTicks;
    if (!writePcr(packet, rewritten)) return false;
    ++pcrRewriteCount_;
    return true;
}

bool CbrTsPacer::isNullPacket(const Packet& packet) noexcept {
    return packetPid(packet) == kNullPid;
}

std::uint16_t CbrTsPacer::packetPid(const Packet& packet) noexcept {
    return static_cast<std::uint16_t>(
        (static_cast<std::uint16_t>(packet[1] & 0x1fU) << 8U) | packet[2]);
}

bool CbrTsPacer::readPcr(
    const Packet& packet,
    std::uint64_t& pcrTicks,
    bool& discontinuity) noexcept {
    pcrTicks = 0;
    discontinuity = false;
    if (packet[0] != kSyncByte) return false;

    const std::uint8_t adaptationControl =
        static_cast<std::uint8_t>((packet[3] >> 4U) & 0x03U);
    if (adaptationControl != 2U && adaptationControl != 3U) return false;

    const std::uint8_t adaptationLength = packet[4];
    if (adaptationLength < 1U || adaptationLength > 183U) return false;
    const std::uint8_t flags = packet[5];
    discontinuity = (flags & 0x80U) != 0;
    if ((flags & 0x10U) == 0 || adaptationLength < 7U) return false;

    const std::uint64_t base =
        (static_cast<std::uint64_t>(packet[6]) << 25U) |
        (static_cast<std::uint64_t>(packet[7]) << 17U) |
        (static_cast<std::uint64_t>(packet[8]) << 9U) |
        (static_cast<std::uint64_t>(packet[9]) << 1U) |
        (static_cast<std::uint64_t>(packet[10]) >> 7U);
    const std::uint64_t extension =
        (static_cast<std::uint64_t>(packet[10] & 0x01U) << 8U) |
        static_cast<std::uint64_t>(packet[11]);
    pcrTicks = base * 300ULL + extension;
    return true;
}

bool CbrTsPacer::writePcr(Packet& packet, std::uint64_t pcrTicks) noexcept {
    if (packet[0] != kSyncByte) return false;
    const std::uint8_t adaptationControl =
        static_cast<std::uint8_t>((packet[3] >> 4U) & 0x03U);
    if (adaptationControl != 2U && adaptationControl != 3U) return false;
    if (packet[4] < 7U || packet[4] > 183U) return false;
    if ((packet[5] & 0x10U) == 0) return false;

    pcrTicks %= kPcrWrapTicks;
    const std::uint64_t base = pcrTicks / 300ULL;
    const std::uint64_t extension = pcrTicks % 300ULL;
    packet[6] = static_cast<std::uint8_t>(base >> 25U);
    packet[7] = static_cast<std::uint8_t>(base >> 17U);
    packet[8] = static_cast<std::uint8_t>(base >> 9U);
    packet[9] = static_cast<std::uint8_t>(base >> 1U);
    packet[10] = static_cast<std::uint8_t>(
        ((base & 0x01ULL) << 7U) | 0x7eU | ((extension >> 8U) & 0x01ULL));
    packet[11] = static_cast<std::uint8_t>(extension & 0xffULL);
    return true;
}

void CbrTsPacer::advanceDeadline() noexcept {
    const std::uint64_t numerator = kDatagramBits * kNanosecondsPerSecond;
    std::uint64_t nanoseconds = numerator / targetBitrate_;
    pacingRemainder_ += numerator % targetBitrate_;
    if (pacingRemainder_ >= targetBitrate_) {
        nanoseconds += pacingRemainder_ / targetBitrate_;
        pacingRemainder_ %= targetBitrate_;
    }
    nextDeadline_ += std::chrono::nanoseconds(nanoseconds);
}

void CbrTsPacer::makeNullPacket(Packet& packet) noexcept {
    packet.fill(0xff);
    packet[0] = kSyncByte;
    packet[1] = 0x1f;
    packet[2] = 0xff;
    packet[3] = static_cast<std::uint8_t>(0x10U | nullContinuityCounter_);
    nullContinuityCounter_ = static_cast<std::uint8_t>(
        (nullContinuityCounter_ + 1U) & 0x0fU);
}

} // namespace dvbstreamer5::media::mpegts
