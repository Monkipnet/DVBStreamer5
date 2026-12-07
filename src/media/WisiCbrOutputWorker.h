#pragma once

#include "media/CbrTsPacer.h"
#include "media/UdpPsiRepeater.h"
#include "media/UdpSocket.h"

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <iostream>
#include <limits>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

#ifndef _WIN32
#include <cerrno>
#include <ctime>
#include <pthread.h>
#include <sched.h>
#include <sys/prctl.h>
#endif

namespace dvbstreamer5::media::network {

// V172 WISI-compatible UDP-CBR output path.
//
// The input/remap/CA thread only appends useful TS packets to an ingress FIFO.
// The sender thread never shares the MPEG-TS pacer lock with the producer. It
// owns a dedicated CLOCK_MONOTONIC transport clock, creates exactly 7x188-byte
// datagrams, fills unused TS slots with PID 0x1fff and sends one datagram per
// transport period. This isolation is deliberate: DVB, HTTP, SRT and HLS all
// use the same physical UDP-CBR clock and therefore have identical output
// timing behaviour.
class WisiCbrOutputWorker {
public:
    using Observer = std::function<void(const std::uint8_t*, std::size_t)>;
    using ErrorCallback = std::function<void(const std::string&)>;

    WisiCbrOutputWorker(
        UdpSocket* socket,
        std::size_t outputIndex,
        std::uint64_t targetBitrate,
        std::atomic<std::uint64_t>* outputBytes,
        std::atomic<bool>* relayRunning,
        Observer observer,
        ErrorCallback errorCallback,
        std::atomic<std::uint64_t>* perOutputBytes = nullptr,
        std::string streamId = {},
        bool sourcePcrPacketPacing = false,
        bool smoothOutputPcr = false)
        : socket_(socket),
          outputIndex_(outputIndex),
          workerId_(nextWorkerId_.fetch_add(1ULL, std::memory_order_relaxed)),
          streamId_(std::move(streamId)),
          pacer_(targetBitrate, sourcePcrPacketPacing, smoothOutputPcr),
          requestedStartupBuffer_(std::chrono::milliseconds(
              mpegts::CbrTsPacer::startupBufferMilliseconds(targetBitrate))),
          startupBuffer_(effectiveStartupBuffer(targetBitrate)),
          outputBytes_(outputBytes),
          perOutputBytes_(perOutputBytes),
          relayRunning_(relayRunning),
          observer_(std::move(observer)),
          errorCallback_(std::move(errorCallback)) {
        if (!socket_ || !outputBytes_ || !relayRunning_) {
            throw std::invalid_argument("WISI CBR worker requires valid relay objects");
        }
        if (observer_) {
            observerThread_ = std::thread(&WisiCbrOutputWorker::observerLoop, this);
        }
        senderThread_ = std::thread(&WisiCbrOutputWorker::senderLoop, this);
    }

    ~WisiCbrOutputWorker() { stop(); }

    WisiCbrOutputWorker(const WisiCbrOutputWorker&) = delete;
    WisiCbrOutputWorker& operator=(const WisiCbrOutputWorker&) = delete;

    bool enqueue(const mpegts::Packet& packet) {
        if (packet[0] != mpegts::kSyncByte) return false;

        // The output remultiplexer owns all NULL stuffing. Do not even put
        // source NULL packets into the producer FIFO; this keeps the ingress
        // lock short for satellite CBR sources that already contain many NULLs.
        if (mpegts::CbrTsPacer::sourcePacketIsNull(packet)) return true;

        const auto now = std::chrono::steady_clock::now();
        std::unique_lock<std::mutex> lock(ingressMutex_);
        while (!stopping_.load(std::memory_order_acquire) &&
               relayRunning_->load(std::memory_order_acquire) &&
               bufferedPackets_.load(std::memory_order_relaxed) >= kMaximumBufferedPackets) {
            ++backpressureWaitEvents_;
            const auto logNow = std::chrono::steady_clock::now();
            if (lastBackpressureLog_ == std::chrono::steady_clock::time_point{} ||
                logNow - lastBackpressureLog_ >= kBackpressureLogInterval) {
                const std::uint64_t events = backpressureWaitEvents_;
                backpressureWaitEvents_ = 0;
                lastBackpressureLog_ = logNow;
                std::cerr << "WISI CBR BACKPRESSURE worker=" << workerId_
                          << " stream_id=" << streamId_
                          << " index=" << outputIndex_
                          << " buffered_kb="
                          << (bufferedPackets_.load(std::memory_order_relaxed) *
                              mpegts::kPacketSize / 1024U)
                          << " limit_kb="
                          << (mpegts::CbrTsPacer::maximumQueuedBytes() / 1024U)
                          << " target_kbps=" << (pacer_.targetBitrate() / 1000ULL)
                          << " pcr_mode=" << (pacer_.sourcePllMode() ? "source" : "fixed")
                          << " source_kbps=" << sourceKbpsSnapshot_.load(std::memory_order_relaxed)
                          << " useful_kbps=" << usefulKbpsSnapshot_.load(std::memory_order_relaxed)
                          << " sent_useful_kbps=" << sentUsefulKbpsSnapshot_.load(std::memory_order_relaxed)
                          << " sent_udp_kbps=" << sentUdpKbpsSnapshot_.load(std::memory_order_relaxed)
                          << " wait_events=" << events
                          << std::endl;
            }
            queueSpaceProducerWaiting_.store(true, std::memory_order_release);
            queueSpace_.wait_for(lock, std::chrono::milliseconds(20));
            queueSpaceProducerWaiting_.store(false, std::memory_order_release);
        }
        queueSpaceProducerWaiting_.store(false, std::memory_order_release);
        if (stopping_.load(std::memory_order_acquire) ||
            !relayRunning_->load(std::memory_order_acquire)) {
            return false;
        }

        ingressQueue_.push_back({packet, now});
        const std::size_t buffered =
            bufferedPackets_.fetch_add(1U, std::memory_order_relaxed) + 1U;
        if (buffered > queuePeakPackets_) queuePeakPackets_ = buffered;
        if (!inputStarted_.load(std::memory_order_relaxed)) {
            firstPacketAt_ = now;
            inputStarted_.store(true, std::memory_order_release);
        }
        lock.unlock();
        ingressReady_.notify_one();
        return true;
    }

    bool started() const noexcept {
        return inputStarted_.load(std::memory_order_acquire);
    }

    std::chrono::steady_clock::time_point nextDeadline() const noexcept {
        const std::int64_t value = nextDeadlineSteadyNs_.load(std::memory_order_relaxed);
        return std::chrono::steady_clock::time_point(std::chrono::nanoseconds(value));
    }

    std::size_t queuedPackets() const noexcept {
        return bufferedPackets_.load(std::memory_order_relaxed);
    }

    void stop() noexcept {
        const bool alreadyStopping =
            stopping_.exchange(true, std::memory_order_acq_rel);
        ingressReady_.notify_all();
        queueSpace_.notify_all();
        {
            std::lock_guard<std::mutex> lock(observerMutex_);
            observerStopping_ = true;
        }
        observerReady_.notify_all();

        if (!alreadyStopping && senderThread_.joinable() &&
            senderThread_.get_id() != std::this_thread::get_id()) {
            senderThread_.join();
        } else if (senderThread_.joinable() &&
                   senderThread_.get_id() != std::this_thread::get_id()) {
            senderThread_.join();
        }
        if (observerThread_.joinable() &&
            observerThread_.get_id() != std::this_thread::get_id()) {
            observerThread_.join();
        }
    }

private:
    struct IngressPacket {
        mpegts::Packet packet {};
        std::chrono::steady_clock::time_point arrival {};
    };

    static constexpr std::size_t kObserverQueueDatagrams = 4096;
    static constexpr std::size_t kObserverBatchDatagrams = 4;
    static constexpr std::size_t kDatagramBytes =
        mpegts::kPacketsPerCbrDatagram * mpegts::kPacketSize;
    static constexpr std::size_t kMaximumBufferedPackets =
        mpegts::CbrTsPacer::maximumQueuedBytes() / mpegts::kPacketSize;
    static constexpr std::uint64_t kNanosecondsPerSecond = 1000000000ULL;
    static constexpr std::uint64_t kSpinGuardNanoseconds = 30000ULL; // 30 us
    static constexpr std::uint64_t kPhaseCorrectionDivisor = 400ULL; // 0.25%
    static constexpr std::uint64_t kClockLogNanoseconds = 5ULL * kNanosecondsPerSecond;
    static constexpr std::uint64_t kStartupQueueUsePercent = 70ULL;
    static constexpr auto kBackpressureLogInterval = std::chrono::seconds(5);

    static std::chrono::milliseconds effectiveStartupBuffer(
        std::uint64_t encodedTargetBitrate) noexcept {
        const std::uint64_t requestedMs =
            mpegts::CbrTsPacer::startupBufferMilliseconds(encodedTargetBitrate);
        if (requestedMs == 0ULL) return std::chrono::milliseconds(0);

        const std::uint64_t physicalBitrate =
            mpegts::CbrTsPacer::decodeTargetBitrate(encodedTargetBitrate);
        if (physicalBitrate == 0ULL) {
            return std::chrono::milliseconds(requestedMs);
        }

        // Keep 30% of the hard 8-MiB reservoir free for source jitter and
        // short useful-payload bursts. V180 allowed a configured startup delay
        // to exceed the physical queue capacity (9300 kbps / 9000 ms was
        // reproduced in production); that can dead-pressure the producer before
        // the sender clock has even started.
        const std::uint64_t safeCapacityMs =
            (static_cast<std::uint64_t>(mpegts::CbrTsPacer::maximumQueuedBytes()) *
             8ULL * 1000ULL * kStartupQueueUsePercent) /
            (physicalBitrate * 100ULL);
        return std::chrono::milliseconds(
            (std::min)(requestedMs, safeCapacityMs));
    }

    void configureSenderScheduling() noexcept {
#ifndef _WIN32
        // Minimise timer coalescing first. This matters more than priority for
        // 2-4 ms UDP periods and is safe even when SCHED_FIFO is unavailable.
        (void)::prctl(PR_SET_TIMERSLACK, 1UL, 0UL, 0UL, 0UL);

        // V182: production A/B testing with 42 CBR senders on four CPUs showed
        // that stable round-robin affinity cuts CPU migrations without changing
        // the transport clock. Derive the pool from this thread's inherited
        // allowed mask, so systemd/cpuset restrictions remain authoritative.
        int affinityCpu = -1;
        int affinityError = 0;
        std::size_t allowedCpuCount = 0;
        cpu_set_t allowedMask {};
        CPU_ZERO(&allowedMask);
        affinityError = ::pthread_getaffinity_np(
            ::pthread_self(), sizeof(allowedMask), &allowedMask);
        if (affinityError == 0) {
            for (int cpu = 0; cpu < CPU_SETSIZE; ++cpu) {
                if (CPU_ISSET(cpu, &allowedMask)) ++allowedCpuCount;
            }
            if (allowedCpuCount > 0) {
                const std::size_t targetSlot = static_cast<std::size_t>(
                    (workerId_ - 1ULL) % allowedCpuCount);
                std::size_t currentSlot = 0;
                for (int cpu = 0; cpu < CPU_SETSIZE; ++cpu) {
                    if (!CPU_ISSET(cpu, &allowedMask)) continue;
                    if (currentSlot++ != targetSlot) continue;

                    cpu_set_t targetMask {};
                    CPU_ZERO(&targetMask);
                    CPU_SET(cpu, &targetMask);
                    affinityError = ::pthread_setaffinity_np(
                        ::pthread_self(), sizeof(targetMask), &targetMask);
                    if (affinityError == 0) affinityCpu = cpu;
                    break;
                }
            } else {
                affinityError = EINVAL;
            }
        }

        sched_param parameters {};
        const int minimum = ::sched_get_priority_min(SCHED_FIFO);
        const int maximum = ::sched_get_priority_max(SCHED_FIFO);
        parameters.sched_priority =
            minimum >= 0 && maximum >= 0 ? (std::min)(maximum, minimum + 1) : 1;
        const int result = ::pthread_setschedparam(
            ::pthread_self(), SCHED_FIFO, &parameters);
        if (result == 0) {
            std::cerr << "WISI CBR sender scheduling worker=" << workerId_
                      << " index=" << outputIndex_
                      << " policy=SCHED_FIFO priority=" << parameters.sched_priority
                      << " timerslack_ns=1"
                      << " affinity_cpu=" << affinityCpu
                      << " affinity_pool=" << allowedCpuCount;
            if (affinityError != 0) {
                std::cerr << " affinity_error=" << affinityError;
            }
            std::cerr << std::endl;
        } else {
            std::cerr << "WISI CBR sender scheduling worker=" << workerId_
                      << " index=" << outputIndex_
                      << " policy=CFS fallback_error=" << result
                      << " timerslack_ns=1"
                      << " affinity_cpu=" << affinityCpu
                      << " affinity_pool=" << allowedCpuCount;
            if (affinityError != 0) {
                std::cerr << " affinity_error=" << affinityError;
            }
            std::cerr << std::endl;
        }
#endif
    }

    static std::uint64_t monotonicNanoseconds() noexcept {
#ifndef _WIN32
        timespec now {};
        if (::clock_gettime(CLOCK_MONOTONIC, &now) != 0) return 0;
        return static_cast<std::uint64_t>(now.tv_sec) * kNanosecondsPerSecond +
            static_cast<std::uint64_t>(now.tv_nsec);
#else
        const auto value = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
        return value > 0 ? static_cast<std::uint64_t>(value) : 0ULL;
#endif
    }

    static void sleepUntilMonotonic(std::uint64_t deadlineNs) noexcept {
        if (deadlineNs == 0) return;
#ifndef _WIN32
        std::uint64_t now = monotonicNanoseconds();
        if (now >= deadlineNs) return;

        // Sleep most of the period in the kernel, then use a very short final
        // spin. This avoids the 100-300 us CFS wakeup error that Chameleon can
        // expose as a transport-rate step, without burning a CPU for the whole
        // 2-4 ms datagram period.
        const std::uint64_t sleepTarget = deadlineNs > kSpinGuardNanoseconds
            ? deadlineNs - kSpinGuardNanoseconds
            : deadlineNs;
        if (sleepTarget > now) {
            timespec ts {};
            ts.tv_sec = static_cast<time_t>(sleepTarget / kNanosecondsPerSecond);
            ts.tv_nsec = static_cast<long>(sleepTarget % kNanosecondsPerSecond);
            int result = 0;
            do {
                result = ::clock_nanosleep(
                    CLOCK_MONOTONIC, TIMER_ABSTIME, &ts, nullptr);
            } while (result == EINTR);
        }
        while ((now = monotonicNanoseconds()) < deadlineNs) {
            // Deliberately empty: at most ~30 us on the production Linux path.
        }
#else
        const auto deadline = std::chrono::steady_clock::time_point(
            std::chrono::nanoseconds(deadlineNs));
        std::this_thread::sleep_until(deadline);
#endif
    }

    std::uint64_t nextPeriodNanoseconds() noexcept {
        const std::uint64_t target = pacer_.targetBitrate();
        const std::uint64_t numerator =
            kDatagramBytes * 8ULL * kNanosecondsPerSecond;
        std::uint64_t nanoseconds = numerator / target;
        periodRemainder_ += numerator % target;
        if (periodRemainder_ >= target) {
            nanoseconds += periodRemainder_ / target;
            periodRemainder_ %= target;
        }
        return (std::max<std::uint64_t>)(nanoseconds, 1ULL);
    }

    bool drainIngress() noexcept {
        std::deque<IngressPacket> pending;
        {
            std::lock_guard<std::mutex> lock(ingressMutex_);
            pending.swap(ingressQueue_);
        }
        for (std::size_t i = 0; i < pending.size(); ++i) {
            auto& item = pending[i];
            // V533: the transport clock drains independently. If the pacer
            // reservoir is full, restore the undrained FIFO prefix instead
            // of shutting down this tile. The next sender tick will retry
            // after emitDatagram() has freed useful packet slots.
            if (!pacer_.canEnqueue(item.packet)) {
                std::lock_guard<std::mutex> lock(ingressMutex_);
                for (std::size_t j = pending.size(); j > i; --j) {
                    ingressQueue_.push_front(std::move(pending[j - 1]));
                }
                return true;
            }
            if (!pacer_.enqueueAt(item.packet, item.arrival)) {
                fail("WISI CBR invalid TS packet in remux input");
                return false;
            }
        }
        return true;
    }

    void fail(const std::string& message) noexcept {
        relayRunning_->store(false, std::memory_order_release);
        stopping_.store(true, std::memory_order_release);
        if (errorCallback_) {
            try { errorCallback_(message); } catch (...) {}
        }
        ingressReady_.notify_all();
        queueSpace_.notify_all();
        observerReady_.notify_all();
    }

    void queueObserverDatagram(const std::uint8_t* data, std::size_t size) noexcept {
        if (!observer_ || !data || size != kDatagramBytes) return;
        bool notify = false;
        {
            std::lock_guard<std::mutex> lock(observerMutex_);
            if (observerQueue_.size() >= kObserverQueueDatagrams) {
                observerQueue_.pop_front();
                ++observerDrops_;
            }
            observerQueue_.emplace_back();
            std::memcpy(observerQueue_.back().data(), data, size);

            // The observer sees a contiguous MPEG-TS byte stream, so batching
            // four physical UDP datagrams changes neither packet order nor the
            // on-wire 7x188 layout. It removes roughly three out of four
            // condition-variable wakeups measured by perf on the 42-CBR-stream
            // production host.
            if (!observerWakePending_ &&
                observerQueue_.size() >= kObserverBatchDatagrams) {
                observerWakePending_ = true;
                notify = true;
            }
        }
        if (notify) observerReady_.notify_one();
    }

    void observerLoop() noexcept {
        try {
            std::array<std::uint8_t, kObserverBatchDatagrams * kDatagramBytes> batch {};
            while (true) {
                std::size_t batchDatagrams = 0;
                bool continueImmediately = false;
                {
                    std::unique_lock<std::mutex> lock(observerMutex_);
                    observerReady_.wait(lock, [this] {
                        return observerStopping_ || observerWakePending_;
                    });
                    if (observerStopping_ && observerQueue_.empty()) break;

                    batchDatagrams = (std::min)(
                        observerQueue_.size(), kObserverBatchDatagrams);
                    for (std::size_t index = 0; index < batchDatagrams; ++index) {
                        const auto& datagram = observerQueue_.front();
                        std::memcpy(
                            batch.data() + index * kDatagramBytes,
                            datagram.data(),
                            kDatagramBytes);
                        observerQueue_.pop_front();
                    }

                    continueImmediately =
                        observerQueue_.size() >= kObserverBatchDatagrams ||
                        (observerStopping_ && !observerQueue_.empty());
                    observerWakePending_ = continueImmediately;
                }

                if (batchDatagrams > 0) {
                    observer_(batch.data(), batchDatagrams * kDatagramBytes);
                }

                // If a backlog already contains another complete batch, the
                // predicate remains true and the next iteration does not sleep.
                (void)continueImmediately;
            }
        } catch (const std::exception& ex) {
            fail(std::string("WISI CBR observer failed: ") + ex.what());
        } catch (...) {
            fail("WISI CBR observer failed");
        }
    }

    void updateClockDiagnostics(
        std::uint64_t sendNs,
        std::uint64_t gapNs,
        std::uint64_t lateNs) noexcept {
        // V173: the 5-second CLOCK line was temporary bring-up telemetry. Keep
        // fault/startup logs, but remove this hot-path diagnostic noise entirely.
        (void)sendNs;
        (void)gapNs;
        (void)lateNs;
        return;

        if (clockWindowStartNs_ == 0) {
            clockWindowStartNs_ = sendNs;
            clockWindowDatagrams_ = 0;
            clockMinGapNs_ = (std::numeric_limits<std::uint64_t>::max)();
            clockMaxGapNs_ = 0;
            clockMaxLateNs_ = 0;
        }
        ++clockWindowDatagrams_;
        if (gapNs > 0) {
            clockMinGapNs_ = (std::min)(clockMinGapNs_, gapNs);
            clockMaxGapNs_ = (std::max)(clockMaxGapNs_, gapNs);
        }
        clockMaxLateNs_ = (std::max)(clockMaxLateNs_, lateNs);

        const std::uint64_t elapsed = sendNs >= clockWindowStartNs_
            ? sendNs - clockWindowStartNs_
            : 0ULL;
        if (elapsed < kClockLogNanoseconds) return;

        const unsigned __int128 bits =
            static_cast<unsigned __int128>(clockWindowDatagrams_) *
            static_cast<unsigned __int128>(kDatagramBytes * 8ULL) *
            static_cast<unsigned __int128>(kNanosecondsPerSecond);
        const std::uint64_t actualBps = elapsed > 0
            ? static_cast<std::uint64_t>(bits / elapsed)
            : 0ULL;
        const std::uint64_t minGapUs =
            clockMinGapNs_ == (std::numeric_limits<std::uint64_t>::max)()
                ? 0ULL : clockMinGapNs_ / 1000ULL;

        std::cerr << "WISI CBR CLOCK worker=" << workerId_
                  << " index=" << outputIndex_
                  << " target_kbps=" << (pacer_.targetBitrate() / 1000ULL)
                  << " actual_kbps=" << (actualBps / 1000ULL)
                  << " min_gap_us=" << minGapUs
                  << " max_gap_us=" << (clockMaxGapNs_ / 1000ULL)
                  << " max_late_us=" << (clockMaxLateNs_ / 1000ULL)
                  << " phase_debt_us=" << (phaseDebtNs_ / 1000ULL)
                  << " buffered_kb="
                  << (bufferedPackets_.load(std::memory_order_relaxed) *
                      mpegts::kPacketSize / 1024U)
                  << " source_kbps=" << (pacer_.sourcePayloadBitrate() / 1000ULL)
                  << " useful_kbps=" << (pacer_.usefulPaceBitrate() / 1000ULL)
                  << " pcr_pids=" << pacer_.pcrPidCount()
                  << " pcr_rewrites=" << pacer_.pcrRewriteCount()
                  << " source_over_target_windows=" << pacer_.sourceOverTargetWindows()
                  << std::endl;

        clockWindowStartNs_ = sendNs;
        clockWindowDatagrams_ = 0;
        clockMinGapNs_ = (std::numeric_limits<std::uint64_t>::max)();
        clockMaxGapNs_ = 0;
        clockMaxLateNs_ = 0;
    }

    void senderLoop() noexcept {
        try {
            configureSenderScheduling();

            if (startupBuffer_ < requestedStartupBuffer_) {
                std::cerr << "WISI CBR STARTUP CAP worker=" << workerId_
                          << " index=" << outputIndex_
                          << " target_kbps=" << (pacer_.targetBitrate() / 1000ULL)
                          << " requested_ms=" << requestedStartupBuffer_.count()
                          << " effective_ms=" << startupBuffer_.count()
                          << " queue_limit_kb="
                          << (mpegts::CbrTsPacer::maximumQueuedBytes() / 1024U)
                          << " reserved_headroom_pct="
                          << (100ULL - kStartupQueueUsePercent)
                          << std::endl;
            }

            // Wait only for the first useful TS packet. The physical transport
            // clock is not started until the configured startup reservoir has
            // been collected, so that intentional delay is never reported as
            // sender lateness.
            {
                std::unique_lock<std::mutex> lock(ingressMutex_);
                ingressReady_.wait(lock, [this] {
                    return stopping_.load(std::memory_order_acquire) ||
                        !relayRunning_->load(std::memory_order_acquire) ||
                        inputStarted_.load(std::memory_order_acquire);
                });
                if (stopping_.load(std::memory_order_acquire) ||
                    !relayRunning_->load(std::memory_order_acquire)) {
                    return;
                }
            }

            const auto startAt = firstPacketAt_ + startupBuffer_;
            while (!stopping_.load(std::memory_order_acquire) &&
                   relayRunning_->load(std::memory_order_acquire) &&
                   std::chrono::steady_clock::now() < startAt) {
                if (!drainIngress()) return;
                std::unique_lock<std::mutex> lock(ingressMutex_);
                ingressReady_.wait_for(lock, std::chrono::milliseconds(20));
            }
            if (stopping_.load(std::memory_order_acquire) ||
                !relayRunning_->load(std::memory_order_acquire)) {
                return;
            }
            if (!drainIngress()) return;
            if (!pacer_.started()) return;

            // Fresh transport anchor after the startup reservoir. No historical
            // input timestamp participates in the physical CBR clock.
            std::uint64_t nextDeadlineNs = monotonicNanoseconds();
            periodRemainder_ = 0;
            phaseDebtNs_ = 0;
            lastSendNs_ = 0;

            // V314: opt-in *output-side* transport diagnostics. Read packets
            // after CBR restamping, before UDP send; never modify packet data.
            // Optional index filter avoids affecting unrelated 40+ CBR outputs.
            const char* diagEnv = std::getenv("DVBSTREAMER5_WISI_CBR_TS_DIAG");
            bool diagEnabled = diagEnv && std::string(diagEnv) == "1";
            const char* diagIndex = std::getenv("DVBSTREAMER5_WISI_CBR_TS_DIAG_INDEX");
            if (diagEnabled && diagIndex && *diagIndex) {
                char* end = nullptr;
                const auto index = std::strtoull(diagIndex, &end, 10);
                if (!end || *end != '\0' ||
                    index != static_cast<unsigned long long>(outputIndex_))
                    diagEnabled = false;
            }
            // V316: optional PCR-vs-video-PTS/DTS telemetry on output TS.
            // Requires V314 TS diagnostics and can be restricted by its INDEX.
            const char* timingEnv = std::getenv("DVBSTREAMER5_WISI_PTS_PCR_DIAG");
            const bool timingEnabled = diagEnabled && timingEnv &&
                std::string(timingEnv) == "1";
            std::uint64_t timingPtsSamples = 0, timingDtsSamples = 0;
            std::uint64_t timingPtsNegative = 0, timingDtsNegative = 0;
            std::int64_t timingPtsMinMs = 0, timingPtsMaxMs = 0;
            std::int64_t timingDtsMinMs = 0, timingDtsMaxMs = 0;
            std::array<int, 8192> lastCc{};
            lastCc.fill(-1);
            std::array<std::uint64_t, 8192> lastPcr{};
            std::array<bool, 8192> havePcr{};
            std::uint64_t diagStartNs = 0;
            std::uint64_t diagDatagrams = 0, diagUseful = 0;
            std::uint64_t diagNull = 0, diagCcErrors = 0, diagTei = 0;
            std::uint64_t diagPcrCount = 0, diagPcrBackwards = 0;
            std::uint64_t diagPcrGapMaxTicks = 0, diagPcrOver100 = 0;
            std::uint64_t diagGapMaxNs = 0, diagLateMaxNs = 0;
            std::uint64_t diagNullOnly = 0;
            // V367: sender-only telemetry. Ingress reads atomic snapshots;
            // it never races against the pacer's mutable PCR/rate estimator.
            std::uint64_t rateWindowStartNs = 0;
            std::uint64_t rateWindowDatagrams = 0;
            std::uint64_t rateWindowUsefulPackets = 0;
            mpegts::UdpPsiRepeater psi;
            auto psiReportAt = std::chrono::steady_clock::now();

            while (!stopping_.load(std::memory_order_acquire) &&
                   relayRunning_->load(std::memory_order_acquire)) {
                if (!drainIngress()) return;

                nextDeadlineSteadyNs_.store(
                    static_cast<std::int64_t>(nextDeadlineNs),
                    std::memory_order_relaxed);
                sleepUntilMonotonic(nextDeadlineNs);
                const std::uint64_t sendNs = monotonicNanoseconds();
                const std::uint64_t lateNs = sendNs > nextDeadlineNs
                    ? sendNs - nextDeadlineNs
                    : 0ULL;

                // Preserve long-term phase without ever doing a burst. Every
                // scheduling delay becomes phase debt and is repaid at at most
                // 0.25% of one datagram period per send.
                const std::uint64_t debtCap = kNanosecondsPerSecond;
                phaseDebtNs_ = (std::min)(
                    debtCap,
                    phaseDebtNs_ + (std::min)(lateNs, debtCap));

                mpegts::CbrDatagram datagram {};
                const auto nowSteady = std::chrono::steady_clock::now();
                if (!pacer_.emitDatagram(nowSteady, datagram)) {
                    // This should only be possible before the first packet; keep
                    // the transport alive as a NULL-only stream if it ever occurs.
                    for (auto& packet : datagram) {
                        packet.fill(0xff);
                        packet[0] = mpegts::kSyncByte;
                        packet[1] = 0x1f;
                        packet[2] = 0xff;
                        packet[3] = 0x10;
                    }
                }

                const std::size_t useful = pacer_.lastDatagramUsefulPackets();
                if (useful > 0) {
                    const std::size_t previous =
                        bufferedPackets_.fetch_sub(useful, std::memory_order_relaxed);
                    if (previous < useful) {
                        bufferedPackets_.store(0, std::memory_order_relaxed);
                    }
                    // Production profiling showed that notify_all() here was
                    // executed for every useful CBR datagram even when no
                    // producer was blocked, creating tens of thousands of
                    // futex wakeups per second. Keep the 20-ms timed wait as a
                    // lost-wakeup safety net and notify only an actual waiter.
                    if (queueSpaceProducerWaiting_.load(std::memory_order_acquire)) {
                        queueSpace_.notify_one();
                    }
                } else if (pacer_.timingLocked()) {
                    ++usefulUnderflowDatagrams_;
                    const auto logNow = std::chrono::steady_clock::now();
                    if (lastUnderflowLog_ == std::chrono::steady_clock::time_point{} ||
                        logNow - lastUnderflowLog_ >= std::chrono::seconds(5)) {
                        lastUnderflowLog_ = logNow;
                        std::cerr << "WISI CBR USEFUL UNDERFLOW worker=" << workerId_
                                  << " index=" << outputIndex_
                                  << " null_only_datagrams=" << usefulUnderflowDatagrams_
                                  << " buffered_kb="
                                  << (bufferedPackets_.load(std::memory_order_relaxed) *
                                      mpegts::kPacketSize / 1024U)
                                  << " source_kbps="
                                  << (pacer_.sourcePayloadBitrate() / 1000ULL)
                                  << " useful_kbps="
                                  << (pacer_.usefulPaceBitrate() / 1000ULL)
                                  << " target_kbps="
                                  << (pacer_.targetBitrate() / 1000ULL)
                                  << " startup_buffer_ms=" << startupBuffer_.count()
                                  << std::endl;
                    }
                }

                // PSI occupies only residual NULL slots, after PCR smoothing.
                psi.process(datagram.data(),datagram.size(),datagram.size(),nowSteady);
                if (nowSteady-psiReportAt >= std::chrono::seconds(15)) {
                    psiReportAt=nowSteady;
                    const auto& s=psi.stats();
                    if(s.patInserted||s.pmtInserted||s.noRoom)
                        std::cerr << "NATIVE UDP PSI STATUS stream_id=" << workerId_
                                  << " output_index=" << outputIndex_ << " mode=cbr"
                                  << " pat_inserted=" << s.patInserted << " pmt_inserted=" << s.pmtInserted
                                  << " pat_max_gap_us=" << s.patMaxGapUs << " pmt_max_gap_us=" << s.pmtMaxGapUs
                                  << " no_room=" << s.noRoom << '\n';
                }
                const auto* bytes =
                    reinterpret_cast<const std::uint8_t*>(datagram.data());
                std::string sendError;
                if (!socket_->send(bytes, kDatagramBytes, sendError)) {
                    fail(sendError.empty()
                        ? "WISI UDP CBR output send failed"
                        : "WISI UDP CBR output send failed: " + sendError);
                    return;
                }
                outputBytes_->fetch_add(kDatagramBytes, std::memory_order_relaxed);
                if (perOutputBytes_) {
                    perOutputBytes_->fetch_add(kDatagramBytes, std::memory_order_relaxed);
                }
                queueObserverDatagram(bytes, kDatagramBytes);

                if (!rateWindowStartNs) rateWindowStartNs = sendNs;
                ++rateWindowDatagrams;
                rateWindowUsefulPackets += useful;
                const std::uint64_t elapsedRateNs = sendNs >= rateWindowStartNs
                    ? sendNs - rateWindowStartNs : 0ULL;
                if (elapsedRateNs >= kNanosecondsPerSecond) {
                    sentUdpKbpsSnapshot_.store(
                        rateWindowDatagrams * kDatagramBytes * 8ULL *
                            1000000ULL / elapsedRateNs,
                        std::memory_order_relaxed);
                    sentUsefulKbpsSnapshot_.store(
                        rateWindowUsefulPackets * mpegts::kPacketSize * 8ULL *
                            1000000ULL / elapsedRateNs,
                        std::memory_order_relaxed);
                    sourceKbpsSnapshot_.store(
                        pacer_.sourcePayloadBitrate() / 1000ULL,
                        std::memory_order_relaxed);
                    usefulKbpsSnapshot_.store(
                        pacer_.usefulPaceBitrate() / 1000ULL,
                        std::memory_order_relaxed);
                    rateWindowStartNs = sendNs;
                    rateWindowDatagrams = 0;
                    rateWindowUsefulPackets = 0;
                }

                const std::uint64_t gapNs = lastSendNs_ > 0 && sendNs >= lastSendNs_
                    ? sendNs - lastSendNs_
                    : 0ULL;
                lastSendNs_ = sendNs;
                updateClockDiagnostics(sendNs, gapNs, lateNs);

                if (diagEnabled) {
                    if (!diagStartNs) diagStartNs = sendNs;
                    ++diagDatagrams;
                    diagUseful += useful;
                    if (!useful) ++diagNullOnly;
                    diagGapMaxNs = (std::max)(diagGapMaxNs, gapNs);
                    diagLateMaxNs = (std::max)(diagLateMaxNs, lateNs);
                    constexpr std::uint64_t kPcrWrap = (1ULL << 33U) * 300ULL;
                    for (const auto& packet : datagram) {
                        if (packet[0] != mpegts::kSyncByte) continue;
                        const unsigned pid =
                            (static_cast<unsigned>(packet[1] & 0x1fU) << 8U) |
                            static_cast<unsigned>(packet[2]);
                        if (pid == 0x1fffU) { ++diagNull; continue; }
                        if (packet[1] & 0x80U) ++diagTei;
                        const unsigned afc = (packet[3] >> 4U) & 3U;
                        const bool payload = (afc & 1U) != 0;
                        const bool adaptation = (afc & 2U) != 0;
                        bool discontinuity = false;
                        if (adaptation && packet[4] > 0 && packet[4] <= 183) {
                            const unsigned flags = packet[5];
                            discontinuity = (flags & 0x80U) != 0;
                            if ((flags & 0x10U) && packet[4] >= 7) {
                                const std::uint64_t base =
                                    (std::uint64_t(packet[6]) << 25U) |
                                    (std::uint64_t(packet[7]) << 17U) |
                                    (std::uint64_t(packet[8]) << 9U) |
                                    (std::uint64_t(packet[9]) << 1U) |
                                    (std::uint64_t(packet[10]) >> 7U);
                                const std::uint64_t ext =
                                    ((std::uint64_t(packet[10]) & 1ULL) << 8U) |
                                    std::uint64_t(packet[11]);
                                const std::uint64_t ticks = base * std::uint64_t{300} + ext;
                                ++diagPcrCount;
                                if (havePcr[pid] && !discontinuity) {
                                    const std::uint64_t forward =
                                        (ticks + kPcrWrap - lastPcr[pid]) % kPcrWrap;
                                    if (forward > kPcrWrap / 2ULL) ++diagPcrBackwards;
                                    else {
                                        diagPcrGapMaxTicks =
                                            (std::max<std::uint64_t>)(diagPcrGapMaxTicks, forward);
                                        if (forward > 2700000ULL) ++diagPcrOver100;
                                    }
                                }
                                lastPcr[pid] = ticks;
                                havePcr[pid] = true;
                            }
                        }
                        if (discontinuity) {
                            lastCc[pid] = -1;
                            havePcr[pid] = false;
                        }
                        if (timingEnabled && payload &&
                            (packet[1] & 0x40U) != 0 && havePcr[pid]) {
                            std::size_t pos = 4;
                            if (adaptation) pos += 1U + packet[4];
                            // PES video stream (E0..EF), PTS/DTS in header,
                            // with room for both five-byte timestamp fields.
                            if (pos + 14U <= mpegts::kPacketSize &&
                                packet[pos] == 0 && packet[pos + 1] == 0 &&
                                packet[pos + 2] == 1 &&
                                (packet[pos + 3] & 0xf0U) == 0xe0U) {
                                const auto flags = packet[pos + 7];
                                const auto headerLen = packet[pos + 8];
                                const auto read90k = [&](std::size_t at) -> std::uint64_t {
                                    return (std::uint64_t((packet[at] >> 1U) & 7U) << 30U) |
                                        (std::uint64_t(packet[at + 1]) << 22U) |
                                        (std::uint64_t(packet[at + 2] >> 1U) << 15U) |
                                        (std::uint64_t(packet[at + 3]) << 7U) |
                                        std::uint64_t(packet[at + 4] >> 1U);
                                };
                                constexpr std::uint64_t kWrap90k = 1ULL << 33U;
                                const auto pcr90k = lastPcr[pid] / std::uint64_t{300};
                                const auto relativeMs = [&](std::uint64_t ts) -> std::int64_t {
                                    const auto diff = (ts + kWrap90k - pcr90k) % kWrap90k;
                                    const auto signedDiff = diff > kWrap90k / 2ULL
                                        ? static_cast<std::int64_t>(diff) -
                                          static_cast<std::int64_t>(kWrap90k)
                                        : static_cast<std::int64_t>(diff);
                                    return signedDiff / 90;
                                };
                                if ((flags & 0x80U) && headerLen >= 5U) {
                                    const auto delta = relativeMs(read90k(pos + 9U));
                                    if (!timingPtsSamples) timingPtsMinMs = timingPtsMaxMs = delta;
                                    else {
                                        timingPtsMinMs = (std::min)(timingPtsMinMs, delta);
                                        timingPtsMaxMs = (std::max)(timingPtsMaxMs, delta);
                                    }
                                    ++timingPtsSamples;
                                    if (delta < 0) ++timingPtsNegative;
                                }
                                if ((flags & 0xc0U) == 0xc0U &&
                                    headerLen >= 10U && pos + 19U <= mpegts::kPacketSize) {
                                    const auto delta = relativeMs(read90k(pos + 14U));
                                    if (!timingDtsSamples) timingDtsMinMs = timingDtsMaxMs = delta;
                                    else {
                                        timingDtsMinMs = (std::min)(timingDtsMinMs, delta);
                                        timingDtsMaxMs = (std::max)(timingDtsMaxMs, delta);
                                    }
                                    ++timingDtsSamples;
                                    if (delta < 0) ++timingDtsNegative;
                                }
                            }
                        }
                        if (payload) {
                            const int cc = packet[3] & 0x0f;
                            if (lastCc[pid] >= 0 && cc != ((lastCc[pid] + 1) & 15))
                                ++diagCcErrors;
                            lastCc[pid] = cc;
                        }
                    }
                    if (sendNs - diagStartNs >= 5000000000ULL) {
                        const auto elapsedNs = sendNs - diagStartNs;
                        const auto actualKbps = elapsedNs
                            ? static_cast<std::uint64_t>(
                                (static_cast<unsigned __int128>(diagDatagrams) *
                                 kDatagramBytes * 8ULL * 1000000ULL) / elapsedNs)
                            : 0ULL;
                        std::cerr << "WISI CBR TS DIAG worker=" << workerId_
                            << " index=" << outputIndex_
                            << " target_kbps=" << (pacer_.targetBitrate() / 1000ULL)
                            << " actual_kbps=" << actualKbps
                            << " datagrams=" << diagDatagrams
                            << " useful_packets=" << diagUseful
                            << " null_packets=" << diagNull
                            << " null_only_datagrams=" << diagNullOnly
                            << " cc_errors=" << diagCcErrors
                            << " tei=" << diagTei
                            << " pcr_count=" << diagPcrCount
                            << " pcr_only_total=" << pacer_.clockOnlyPcrPackets()
                            << " pcr_gap_max_ms=" << (diagPcrGapMaxTicks / 27000ULL)
                            << " pcr_gap_over100=" << diagPcrOver100
                            << " pcr_backwards=" << diagPcrBackwards
                            << " udp_gap_max_us=" << (diagGapMaxNs / 1000ULL)
                            << " sender_late_max_us=" << (diagLateMaxNs / 1000ULL)
                            << " buffered_kb="
                            << (bufferedPackets_.load(std::memory_order_relaxed) *
                                mpegts::kPacketSize / 1024U)
                            << " source_kbps=" << (pacer_.sourcePayloadBitrate() / 1000ULL)
                            << " useful_kbps=" << (pacer_.usefulPaceBitrate() / 1000ULL)
                            << std::endl;
                        diagStartNs = sendNs;
                        diagDatagrams = diagUseful = diagNull = diagCcErrors = diagTei = 0;
                        diagPcrCount = diagPcrBackwards = diagPcrGapMaxTicks = 0;
                        diagPcrOver100 = diagGapMaxNs = diagLateMaxNs = diagNullOnly = 0;
                        if (timingEnabled) {
                            std::cerr << "WISI VIDEO CLOCK DIAG worker=" << workerId_
                                      << " index=" << outputIndex_
                                      << " pts_samples=" << timingPtsSamples
                                      << " pts_minus_pcr_min_ms=" << timingPtsMinMs
                                      << " pts_minus_pcr_max_ms=" << timingPtsMaxMs
                                      << " pts_before_pcr=" << timingPtsNegative
                                      << " dts_samples=" << timingDtsSamples
                                      << " dts_minus_pcr_min_ms=" << timingDtsMinMs
                                      << " dts_minus_pcr_max_ms=" << timingDtsMaxMs
                                      << " dts_before_pcr=" << timingDtsNegative
                                      << " pcr_mode=" << (pacer_.sourcePllMode()
                                          ? "preserved" : "restamped")
                                      << std::endl;
                            timingPtsSamples = timingDtsSamples = 0;
                            timingPtsNegative = timingDtsNegative = 0;
                            timingPtsMinMs = timingPtsMaxMs = 0;
                            timingDtsMinMs = timingDtsMaxMs = 0;
                        }
                    }
                }

                if (!firstSendLogged_) {
                    firstSendLogged_ = true;
                    std::cerr << "WISI CBR start worker=" << workerId_
                              << " stream_id=" << streamId_
                              << " index=" << outputIndex_
                              << " target_kbps=" << (pacer_.targetBitrate() / 1000ULL)
                              << " datagram_bytes=" << kDatagramBytes
                              << " ts_packets_per_datagram=" << mpegts::kPacketsPerCbrDatagram
                              << " requested_startup_buffer_ms="
                              << requestedStartupBuffer_.count()
                              << " startup_buffer_ms=" << startupBuffer_.count()
                              << " ingress_clock=decoupled"
                              << " source_null=regenerated"
                              << " source_pcr="
                              << (pacer_.outputPcrSmoothing() ? "physical-slot-restamped" :
                                  (pacer_.sourcePllMode() ? "preserved" : "restamped-all-pids"))
                              << " pcr_schedule="
                              << (pacer_.outputPcrSmoothing() ? "physical-slot-20ms-pcr-only" :
                                  (pacer_.sourcePllMode() ? "source-timeline" : "output-cbr-slot-clock"))
                              << " pts_dts=preserved"
                              << " pcr_smoothing_test=" << (pacer_.outputPcrSmoothing() ? 1 : 0)
                              << " useful_schedule="
                              << (pacer_.sourceTimelinePacing() ? "pcr-intervals" : "legacy-rate")
                              << " auto_tune=off"
                              << " catchup_burst=off"
                              << " phase_recovery_max_pct=0.25"
                              << " sender_clock=CLOCK_MONOTONIC_ABSTIME"
                              << " observer_batch_datagrams="
                              << (observer_ ? kObserverBatchDatagrams : 0U)
                              << std::endl;
                    std::cerr << "NATIVE UDP OUTPUT first_send worker=" << workerId_
                              << " index=" << outputIndex_
                              << " type=udp-cbr profile=wisi-fixed-cbr-v172"
                              << " sender_thread=dedicated"
                              << std::endl;
                }

                const std::uint64_t periodNs = nextPeriodNanoseconds();
                const std::uint64_t maximumCorrection =
                    (std::max<std::uint64_t>)(1ULL,
                        periodNs / kPhaseCorrectionDivisor);
                const std::uint64_t correction =
                    (std::min)(phaseDebtNs_, maximumCorrection);
                phaseDebtNs_ -= correction;
                nextDeadlineNs = sendNs + periodNs - correction;
            }
        } catch (const std::exception& ex) {
            fail(std::string("WISI CBR sender failed: ") + ex.what());
        } catch (...) {
            fail("WISI CBR sender failed");
        }
    }

    UdpSocket* socket_ = nullptr;
    std::size_t outputIndex_ = 0;
    inline static std::atomic<std::uint64_t> nextWorkerId_ {1ULL};
    const std::uint64_t workerId_;
    const std::string streamId_;
    mpegts::CbrTsPacer pacer_;
    const std::chrono::milliseconds requestedStartupBuffer_;
    const std::chrono::milliseconds startupBuffer_;
    std::atomic<std::uint64_t>* outputBytes_ = nullptr;
    // V342: counter for quality graph only, not a transport control.
    std::atomic<std::uint64_t>* perOutputBytes_ = nullptr;
    std::atomic<bool>* relayRunning_ = nullptr;
    Observer observer_;
    ErrorCallback errorCallback_;

    std::atomic<bool> stopping_ {false};
    std::atomic<bool> inputStarted_ {false};
    std::atomic<std::size_t> bufferedPackets_ {0};
    std::atomic<std::int64_t> nextDeadlineSteadyNs_ {0};
    std::atomic<bool> queueSpaceProducerWaiting_ {false};
    // Populated only by the dedicated sender; read without touching pacer_.
    std::atomic<std::uint64_t> sourceKbpsSnapshot_ {0};
    std::atomic<std::uint64_t> usefulKbpsSnapshot_ {0};
    std::atomic<std::uint64_t> sentUsefulKbpsSnapshot_ {0};
    std::atomic<std::uint64_t> sentUdpKbpsSnapshot_ {0};

    std::mutex ingressMutex_;
    std::condition_variable ingressReady_;
    std::condition_variable queueSpace_;
    std::deque<IngressPacket> ingressQueue_;
    std::chrono::steady_clock::time_point firstPacketAt_ {};
    std::chrono::steady_clock::time_point lastBackpressureLog_ {};
    std::uint64_t backpressureWaitEvents_ = 0;
    std::size_t queuePeakPackets_ = 0;

    bool firstSendLogged_ = false;
    std::uint64_t periodRemainder_ = 0;
    std::uint64_t phaseDebtNs_ = 0;
    std::uint64_t lastSendNs_ = 0;
    std::uint64_t usefulUnderflowDatagrams_ = 0;
    std::chrono::steady_clock::time_point lastUnderflowLog_ {};

    std::uint64_t clockWindowStartNs_ = 0;
    std::uint64_t clockWindowDatagrams_ = 0;
    std::uint64_t clockMinGapNs_ = (std::numeric_limits<std::uint64_t>::max)();
    std::uint64_t clockMaxGapNs_ = 0;
    std::uint64_t clockMaxLateNs_ = 0;

    std::thread senderThread_;

    std::mutex observerMutex_;
    std::condition_variable observerReady_;
    std::deque<std::array<std::uint8_t, kDatagramBytes>> observerQueue_;
    bool observerStopping_ = false;
    bool observerWakePending_ = false;
    std::uint64_t observerDrops_ = 0;
    std::thread observerThread_;
};

} // namespace dvbstreamer5::media::network
