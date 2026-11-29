#include "media/SharedDvbInputPool.h"
#include "media/SharedDvbTuneKey.h"
#include "media/TransportStream.h"
#include "media/InputStageDiagnostic.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <condition_variable>
#include <chrono>
#include <cstdlib>
#include <cstdint>
#include <deque>
#include <exception>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <thread>
#include <utility>
#include <vector>

namespace dvbstreamer5::media::network {
namespace {

constexpr std::size_t kReadChunkBytes = 64 * 1024;
constexpr std::size_t kSubscriberQueueBytes = 8 * 1024 * 1024;

std::string frontendKey(const LinuxDvbTuneConfig& config) {
    return std::to_string(config.adapter) + ":" + std::to_string(config.frontend);
}


bool logCounter(std::uint64_t value) {
    return value <= 3 || (value != 0 && (value & (value - 1)) == 0);
}

} // namespace

struct SharedDvbInputPool::Impl {
    struct Subscriber {
        std::string streamId;
        inputdiag::Probe rawDiag;
        DataCallback onData;
        FinishCallback onFinish;
        std::shared_ptr<SharedDvbPidAdmission> pidAdmission;

        std::mutex mutex;
        std::condition_variable condition;
        std::deque<std::shared_ptr<const std::vector<std::uint8_t>>> queue;
        std::size_t queuedBytes = 0;
        std::atomic<bool> stop{false};
        bool sourceFinished = false;
        std::string finishError;
        std::uint64_t droppedChunks = 0;
        int jitterMs = 0;
        std::thread worker;
    };

    struct Bus {
        std::string key;
        std::string frontend;
        LinuxDvbTuneConfig tune;
        LinuxDvbInput input;
        std::unique_ptr<DvbNitMonitor> nit;

        std::mutex mutex;
        std::map<std::string, std::shared_ptr<Subscriber>> subscribers;
        std::atomic<bool> stop{false};
        std::atomic<bool> running{false};
        std::atomic<int> jitterMs{0};
        bool keepWarmOnIdle = false;
        std::string sourceError;
        std::thread reader;
    };

    mutable std::mutex mutex;
    std::map<std::string, std::shared_ptr<Bus>> buses;
    std::map<std::string, std::string> streamBus;
    std::map<std::string, std::string> frontendOwner;

    static void runSubscriber(const std::shared_ptr<Subscriber>& subscriber) {
        const char* diagnosticId = std::getenv("DVBSTREAMER5_DIAG_INPUT_STREAM_ID");
        const bool diagnostic = diagnosticId && *diagnosticId &&
                                subscriber->streamId == diagnosticId;
        std::uint64_t diagChunks = 0, diagGapMaxMs = 0;
        std::uint64_t diagGapsOver200Ms = 0, diagCallbackMaxMs = 0;
        std::uint64_t diagCallbacksOver100Ms = 0, diagEmptyWaitMaxMs = 0;
        std::uint64_t slowCallbackEvents = 0;
        inputdiag::Probe queueDiag(subscriber->streamId,"shared_queue");
        std::size_t diagPendingPeakBytes = 0;
        auto lastChunkAt = std::chrono::steady_clock::time_point{};
        for (;;) {
            std::shared_ptr<const std::vector<std::uint8_t>> chunk;
            bool finished = false;
            std::size_t diagQueueDepth = 0;
            std::uint64_t diagDroppedChunks = 0;
            std::string finishError;
            const auto waitBegin = std::chrono::steady_clock::now();
            {
                std::unique_lock<std::mutex> lock(subscriber->mutex);
                subscriber->condition.wait(lock, [&] {
                    return subscriber->stop.load(std::memory_order_acquire) ||
                        !subscriber->queue.empty() ||
                        subscriber->sourceFinished;
                });

                if (subscriber->stop.load(std::memory_order_acquire)) break;

                if (!subscriber->queue.empty()) {
                    chunk = std::move(subscriber->queue.front());
                    subscriber->queue.pop_front();
                    subscriber->queuedBytes -= chunk ? chunk->size() : 0;
                    diagQueueDepth = subscriber->queuedBytes;
                    diagDroppedChunks = subscriber->droppedChunks;
                    if (diagnostic) {
                        diagPendingPeakBytes = std::max(
                            diagPendingPeakBytes, subscriber->queuedBytes);
                    }
                } else if (subscriber->sourceFinished) {
                    finished = true;
                    finishError = subscriber->finishError;
                }
            }

            if (chunk && !chunk->empty()) {
                const auto callbackBegin = std::chrono::steady_clock::now();
                if (diagnostic) {
                    if (lastChunkAt.time_since_epoch().count() != 0) {
                        const auto gapMs = static_cast<std::uint64_t>(
                            std::chrono::duration_cast<std::chrono::milliseconds>(
                                callbackBegin - lastChunkAt).count());
                        diagGapMaxMs = std::max(diagGapMaxMs, gapMs);
                        if (gapMs > 200) ++diagGapsOver200Ms;
                    }
                    const auto waitedMs = static_cast<std::uint64_t>(
                        std::chrono::duration_cast<std::chrono::milliseconds>(
                            callbackBegin - waitBegin).count());
                    diagEmptyWaitMaxMs = std::max(
                        diagEmptyWaitMaxMs, waitedMs);
                    lastChunkAt = callbackBegin;
                }
                queueDiag.transport(chunk->data(),chunk->size());
                bool accepted = false;
                try {
                    accepted = subscriber->onData &&
                        subscriber->onData(chunk->data(), chunk->size());
                } catch (const std::exception& ex) {
                    std::cerr << "SHARED DVB subscriber callback failed stream="
                              << subscriber->streamId
                              << " error=" << ex.what() << std::endl;
                } catch (...) {
                    std::cerr << "SHARED DVB subscriber callback failed stream="
                              << subscriber->streamId
                              << " error=unknown exception" << std::endl;
                }
                const auto callbackEnd = std::chrono::steady_clock::now();
                const auto callbackMs = static_cast<std::uint64_t>(
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        callbackEnd - callbackBegin).count());
                queueDiag.queue(diagQueueDepth,diagDroppedChunks,
                    static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(callbackBegin-waitBegin).count()),
                    static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(callbackEnd-callbackBegin).count()));
                if (callbackMs > 100 && logCounter(++slowCallbackEvents)) {
                    std::cerr << "SHARED DVB SUBSCRIBER SLOW stream="
                              << subscriber->streamId
                              << " callback_ms=" << callbackMs
                              << " input_bytes=" << chunk->size()
                              << " occurrences=" << slowCallbackEvents
                              << std::endl;
                }
                if (diagnostic) {
                    diagCallbackMaxMs = std::max(diagCallbackMaxMs, callbackMs);
                    if (callbackMs > 100) ++diagCallbacksOver100Ms;
                    if (++diagChunks >= 125) {
                        std::cerr << "SHARED DVB SUBSCRIBER CADENCE"
                                  << " stream_id=" << subscriber->streamId
                                  << " chunks=" << diagChunks
                                  << " chunk_gap_max_ms=" << diagGapMaxMs
                                  << " chunk_gaps_over_200ms=" << diagGapsOver200Ms
                                  << " callback_max_ms=" << diagCallbackMaxMs
                                  << " callback_over_100ms=" << diagCallbacksOver100Ms
                                  << " queue_wait_max_ms=" << diagEmptyWaitMaxMs
                                  << " pending_peak_bytes=" << diagPendingPeakBytes
                                  << std::endl;
                        diagChunks = 0;
                        diagGapMaxMs = 0;
                        diagGapsOver200Ms = 0;
                        diagCallbackMaxMs = 0;
                        diagCallbacksOver100Ms = 0;
                        diagEmptyWaitMaxMs = 0;
                        diagPendingPeakBytes = 0;
                    }
                }
                if (!accepted) break;
                continue;
            }

            if (finished) {
                try {
                    if (subscriber->onFinish) subscriber->onFinish(finishError);
                } catch (...) {
                }
                break;
            }
        }

        std::lock_guard<std::mutex> lock(subscriber->mutex);
        subscriber->queue.clear();
        subscriber->queuedBytes = 0;
    }

    static void enqueue(
        const std::shared_ptr<Subscriber>& subscriber,
        const std::shared_ptr<const std::vector<std::uint8_t>>& chunk) {
        if (!subscriber || !chunk || chunk->empty() ||
            subscriber->stop.load(std::memory_order_acquire)) {
            return;
        }

        // Selection happens outside the subscriber queue lock. The source
        // producer drops only foreign-service PIDs, never the subscribed
        // service, its PSI/ECM or EIT needed for EPG.
        const auto selectedChunk =
            filterSharedDvbPidChunk(chunk, subscriber->pidAdmission);
        if (!selectedChunk || selectedChunk->empty()) return;

        bool dropped = false;
        bool notify = false;
        std::uint64_t droppedCount = 0;
        {
            std::lock_guard<std::mutex> lock(subscriber->mutex);
            if (subscriber->stop.load(std::memory_order_acquire) ||
                subscriber->sourceFinished) {
                return;
            }

            while (!subscriber->queue.empty() &&
                   subscriber->queuedBytes + selectedChunk->size() > kSubscriberQueueBytes) {
                const auto& oldest = subscriber->queue.front();
                subscriber->queuedBytes -= oldest ? oldest->size() : 0;
                subscriber->queue.pop_front();
                ++subscriber->droppedChunks;
                dropped = true;
            }

            if (selectedChunk->size() > kSubscriberQueueBytes) {
                ++subscriber->droppedChunks;
                dropped = true;
            } else {
                // V10.8.119: only wake the subscriber when the queue transitions
                // from empty to non-empty. Once awake, runSubscriber drains the
                // queue without sleeping again while data remains, so notifying
                // on every 64 KiB tuner chunk only creates redundant futex wakeups.
                notify = subscriber->queue.empty();
                subscriber->queuedBytes += selectedChunk->size();
                subscriber->queue.push_back(selectedChunk);
            }
            droppedCount = subscriber->droppedChunks;
        }

        if (dropped && logCounter(droppedCount)) {
            std::cerr << "SHARED DVB subscriber queue drop stream="
                      << subscriber->streamId
                      << " count=" << droppedCount
                      << " max_bytes=" << kSubscriberQueueBytes
                      << std::endl;
        }
        if (notify) subscriber->condition.notify_one();
    }

    static void finishSource(
        const std::shared_ptr<Bus>& bus,
        const std::string& error) {
        std::vector<std::shared_ptr<Subscriber>> subscribers;
        {
            std::lock_guard<std::mutex> lock(bus->mutex);
            bus->sourceError = error;
            for (const auto& [id, subscriber] : bus->subscribers) {
                (void)id;
                subscribers.push_back(subscriber);
            }
        }

        for (const auto& subscriber : subscribers) {
            {
                std::lock_guard<std::mutex> lock(subscriber->mutex);
                subscriber->sourceFinished = true;
                subscriber->finishError = error;
            }
            subscriber->condition.notify_one();
        }
    }

    static void runBus(const std::shared_ptr<Bus>& bus) {
        std::array<std::uint8_t, kReadChunkBytes> buffer {};
        // Linux DVB DVR read() may split TS packets at arbitrary byte offsets.
        // Frame once per physical tuner before PID-selective fanout so no
        // partial packet crosses separately filtered subscriber chunks.
        dvbstreamer5::media::mpegts::PacketFramer sourceFramer;
        std::string error;
        std::uint64_t diagReads = 0, diagReadBytes = 0;
        std::uint64_t diagReadGapMaxMs = 0, diagReadGapsOver200Ms = 0;
        std::uint64_t diagPollMaxMs = 0, diagPollTimeouts = 0;
        auto lastReadAt = std::chrono::steady_clock::time_point{};

        // Opt-in shared DVB jitter smoothing; disabled by default.
        // One queue per physical frontend, before service fan-out.
        // The active delay follows the maximum requested by the DVB tiles
        // sharing this physical transponder. No global environment override.

        struct TimedDvbChunk {
            std::chrono::steady_clock::time_point at;
            std::shared_ptr<const std::vector<std::uint8_t>> data;
        };
        std::deque<TimedDvbChunk> jitterQueue;
        std::size_t jitterBytes = 0;
        constexpr std::size_t kJitterMaxBytes = 8U * 1024U * 1024U;
        auto dispatchChunk = [&](const std::shared_ptr<const std::vector<std::uint8_t>>& chunk) {
            std::vector<std::shared_ptr<Subscriber>> subscribers;
            {
                std::lock_guard<std::mutex> lock(bus->mutex);
                subscribers.reserve(bus->subscribers.size());
                for (const auto& entry : bus->subscribers)
                    subscribers.push_back(entry.second);
            }
            for (const auto& subscriber : subscribers)
                enqueue(subscriber, chunk);
        };
        auto drainJitter = [&](bool force) {
            const auto now = std::chrono::steady_clock::now();
            while (!jitterQueue.empty()) {
                const auto age = std::chrono::duration_cast<std::chrono::milliseconds>(
                    now - jitterQueue.front().at).count();
                if (!force && age < bus->jitterMs.load(std::memory_order_relaxed) && jitterBytes <= kJitterMaxBytes)
                    break;
                auto chunk = std::move(jitterQueue.front().data);
                jitterBytes -= chunk->size();
                jitterQueue.pop_front();
                dispatchChunk(chunk);
            }
        };

        std::cerr << "SHARED DVB SOURCE running frontend=" << bus->frontend
                  << " key=" << bus->key << std::endl;

        while (!bus->stop.load(std::memory_order_acquire)) {
            std::size_t received = 0;
            const auto readBegin = std::chrono::steady_clock::now();
            if (!bus->input.read(
                    buffer.data(), buffer.size(), received,
                    bus->jitterMs.load(std::memory_order_relaxed) > 0 ? 20 : 250, error)) {
                if (bus->stop.load(std::memory_order_acquire)) break;
                if (error.empty()) error = "shared DVB input read failed";
                bus->running.store(false, std::memory_order_release);
                std::cerr << "SHARED DVB SOURCE failed frontend="
                          << bus->frontend
                          << " error=" << error << std::endl;
                finishSource(bus, error);
                break;
            }
            const auto readEnd = std::chrono::steady_clock::now();
            const auto pollMs = static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    readEnd - readBegin).count());
            diagPollMaxMs = std::max(diagPollMaxMs, pollMs);
            if (received == 0) {
                ++diagPollTimeouts;
                if (!jitterQueue.empty()) drainJitter(false);
                continue;
            }
            if (lastReadAt.time_since_epoch().count() != 0) {
                const auto gapMs = static_cast<std::uint64_t>(
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        readEnd - lastReadAt).count());
                diagReadGapMaxMs = std::max(diagReadGapMaxMs, gapMs);
                if (gapMs > 200) ++diagReadGapsOver200Ms;
            }
            lastReadAt = readEnd;
            diagReadBytes += received;
            if (++diagReads >= 125) {
                // Only the explicitly selected diagnostic stream's physical
                // transponder is logged, including when several buses share
                // this process. Check membership at the sample boundary, not
                // on every DVB read.
                const char* diagnosticId =
                    std::getenv("DVBSTREAMER5_DIAG_INPUT_STREAM_ID");
                bool logBus = false;
                if (diagnosticId && *diagnosticId) {
                    std::lock_guard<std::mutex> lock(bus->mutex);
                    logBus = bus->subscribers.find(diagnosticId) !=
                             bus->subscribers.end();
                }
                if (logBus) {
                std::cerr << "SHARED DVB SOURCE CADENCE"
                          << " frontend=" << bus->frontend
                          << " read_chunks=" << diagReads
                          << " read_bytes=" << diagReadBytes
                          << " read_gap_max_ms=" << diagReadGapMaxMs
                          << " read_gaps_over_200ms=" << diagReadGapsOver200Ms
                          << " poll_max_ms=" << diagPollMaxMs
                          << " poll_empty=" << diagPollTimeouts
                          << std::endl;
                }
                diagReads = 0;
                diagReadBytes = 0;
                diagReadGapMaxMs = 0;
                diagReadGapsOver200Ms = 0;
                diagPollMaxMs = 0;
                diagPollTimeouts = 0;
            }

            // Observe the full-MPTS before per-service filtering. One passive
            // PID 0x10 parser per physical frontend, even with many channels.
            if (bus->nit) bus->nit->observe(buffer.data(), received);

            std::vector<std::shared_ptr<Subscriber>> subscribers;
            {
                std::lock_guard<std::mutex> lock(bus->mutex);
                subscribers.reserve(bus->subscribers.size());
                for (const auto& [id, subscriber] : bus->subscribers) {
                    (void)id;
                    subscribers.push_back(subscriber);
                }
            }

            // Warm standby deliberately keeps the frontend/DVR reader alive so
            // DVB LOCK, LNB voltage and tone are preserved, but there is no
            // service pipeline to feed. Drain the kernel DVR buffer and discard
            // the bytes without allocating/copying transport chunks while the
            // subscriber set is empty.
            if (subscribers.empty()) {
                sourceFramer.reset();
                continue;
            }

            // Frame once on the producer rather than once in every service.
            // The trusted fast path does a single ordered copy; a split DVR
            // packet remains buffered until the next read. This guarantees
            // that early per-subscriber PID selection never loses partial TS.
            std::vector<std::uint8_t> aligned;
            aligned.reserve(received + dvbstreamer5::media::mpegts::kPacketSize);
            sourceFramer.visitTrustedAlignedInline(
                buffer.data(), received, [&](const std::uint8_t* packet) {
                    aligned.insert(
                        aligned.end(), packet,
                        packet + dvbstreamer5::media::mpegts::kPacketSize);
                    return true;
                });
            if (aligned.empty()) continue;
            for (const auto& subscriber : subscribers)
                subscriber->rawDiag.transport(aligned.data(),aligned.size());
            auto chunk = std::make_shared<const std::vector<std::uint8_t>>(
                std::move(aligned));
            if (bus->jitterMs.load(std::memory_order_relaxed) > 0 || !jitterQueue.empty()) {
                jitterBytes += chunk->size();
                jitterQueue.push_back({readEnd, chunk});
                // Never drop packets here: when memory pressure is reached,
                // release the oldest chunk immediately, preserving TS order.
                drainJitter(false);
            } else {
                for (const auto& subscriber : subscribers)
                    enqueue(subscriber, chunk);
            }
        }

        // On shutdown discard remaining queued input. Do not invoke service
        // callbacks from the reader after stop has been requested.
        jitterQueue.clear();
        jitterBytes = 0;
        bus->input.close();
        bus->running.store(false, std::memory_order_release);
        std::cerr << "SHARED DVB SOURCE stopped frontend="
                  << bus->frontend << std::endl;
    }

    static void stopSubscriber(
        const std::shared_ptr<Subscriber>& subscriber) noexcept {
        if (!subscriber) return;
        subscriber->stop.store(true, std::memory_order_release);
        subscriber->condition.notify_all();
        if (subscriber->worker.joinable()) {
            try {
                subscriber->worker.join();
            } catch (...) {
            }
        }
    }

    static void stopBus(const std::shared_ptr<Bus>& bus) noexcept {
        if (!bus) return;
        bus->stop.store(true, std::memory_order_release);
        if (bus->reader.joinable()) {
            try {
                bus->reader.join();
            } catch (...) {
            }
        }
        bus->input.close();
        bus->running.store(false, std::memory_order_release);
    }

    bool subscribe(
        const std::string& streamId,
        const LinuxDvbTuneConfig& requested,
        DataCallback onData,
        FinishCallback onFinish,
        std::string& error,
        bool keepWarmOnIdle,
        std::shared_ptr<SharedDvbPidAdmission> pidAdmission) {
        error.clear();
        if (streamId.empty() || !onData) {
            error = "shared DVB subscription requires stream id and data callback";
            return false;
        }

        LinuxDvbTuneConfig tune = requested;
        tune.pids = "8192";
        const std::string key = sharedDvbTransponderKey(tune);
        const std::string frontend = frontendKey(tune);

        std::shared_ptr<Bus> bus;
        bool createdBus = false;
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (streamBus.count(streamId)) {
                error = "stream already has a shared DVB subscription";
                return false;
            }

            auto owner = frontendOwner.find(frontend);
            if (owner != frontendOwner.end() && owner->second != key) {
                const std::string oldKey = owner->second;
                auto oldBusIt = buses.find(oldKey);
                bool busy = false;
                std::shared_ptr<Bus> oldBus;
                if (oldBusIt != buses.end()) {
                    oldBus = oldBusIt->second;
                    if (oldBus) {
                        std::lock_guard<std::mutex> busLock(oldBus->mutex);
                        busy = !oldBus->subscribers.empty();
                    }
                }

                if (busy) {
                    // Only safe physical tuning fields are logged: never log
                    // full DVB URIs, Unicable PINs or media credentials.
                    if (oldBus && (isTerrestrialDvbSystem(tune.deliverySystem) ||
                                   isTerrestrialDvbSystem(oldBus->tune.deliverySystem))) {
                        std::cerr << "SHARED DVB TUNE CONFLICT"
                                  << " frontend=" << frontend
                                  << " current_sys=" << oldBus->tune.deliverySystem
                                  << " current_rf_khz=" << oldBus->tune.frequencyKHz
                                  << " current_bw_hz=" << oldBus->tune.bandwidthHz
                                  << " current_plp=" << oldBus->tune.streamId
                                  << " requested_sys=" << tune.deliverySystem
                                  << " requested_rf_khz=" << tune.frequencyKHz
                                  << " requested_bw_hz=" << tune.bandwidthHz
                                  << " requested_plp=" << tune.streamId
                                  << std::endl;
                    }
                    error =
                        "DVB frontend adapter" + std::to_string(tune.adapter) +
                        "/frontend" + std::to_string(tune.frontend) +
                        " is already tuned to another transponder";
                    return false;
                }

                // A frontend in warm standby has no service consumers. It may
                // therefore be retuned for a different requested transponder.
                // Stop only the transport reader; there is no decoder/CA/HLS
                // pipeline attached while the subscriber set is empty.
                if (oldBusIt != buses.end()) buses.erase(oldBusIt);
                frontendOwner.erase(owner);
                if (oldBus) {
                    std::cerr << "SHARED DVB STANDBY retune frontend=" << frontend
                              << " old_key=" << oldKey
                              << " new_key=" << key << std::endl;
                    stopBus(oldBus);
                }
            }

            const auto existing = buses.find(key);
            if (existing != buses.end()) {
                bus = existing->second;
                if (!bus || !bus->running.load(std::memory_order_acquire)) {
                    if (bus) {
                        std::lock_guard<std::mutex> busLock(bus->mutex);
                        error = !bus->sourceError.empty()
                            ? bus->sourceError
                            : "shared DVB source is not running";
                    } else {
                        error = "shared DVB source is not running";
                    }
                    return false;
                }
                bus->keepWarmOnIdle = bus->keepWarmOnIdle || keepWarmOnIdle;
            } else {
                bus = std::make_shared<Bus>();
                bus->key = key;
                bus->frontend = frontend;
                bus->tune = tune;
                bus->nit = std::make_unique<DvbNitMonitor>(tune.frequencyKHz, tune.polarity);
                bus->keepWarmOnIdle = keepWarmOnIdle;

                if (!bus->input.open(tune, error)) {
                    return false;
                }

                bus->running.store(true, std::memory_order_release);
                try {
                    bus->reader = std::thread([bus] { runBus(bus); });
                } catch (const std::exception& ex) {
                    bus->running.store(false, std::memory_order_release);
                    bus->input.close();
                    error = std::string("cannot start shared DVB source thread: ") + ex.what();
                    return false;
                }

                buses[key] = bus;
                frontendOwner[frontend] = key;
                createdBus = true;
            }

            auto subscriber = std::make_shared<Subscriber>();
            subscriber->streamId = streamId;
            subscriber->rawDiag.configure(streamId,"dvr_aligned");
            subscriber->jitterMs = requested.jitterMs;
            subscriber->pidAdmission = std::move(pidAdmission);
            subscriber->onData = std::move(onData);
            subscriber->onFinish = std::move(onFinish);

            {
                std::lock_guard<std::mutex> busLock(bus->mutex);
                bus->subscribers[streamId] = subscriber;
                int effectiveJitter = 0;
                for (const auto& entry : bus->subscribers)
                    effectiveJitter = std::max(effectiveJitter, entry.second->jitterMs);
                bus->jitterMs.store(effectiveJitter, std::memory_order_release);
                if (!bus->running.load(std::memory_order_acquire)) {
                    subscriber->sourceFinished = true;
                    subscriber->finishError = bus->sourceError.empty()
                        ? "shared DVB source stopped"
                        : bus->sourceError;
                }
            }

            try {
                subscriber->worker = std::thread([subscriber] {
                    runSubscriber(subscriber);
                });
            } catch (const std::exception& ex) {
                {
                    std::lock_guard<std::mutex> busLock(bus->mutex);
                    bus->subscribers.erase(streamId);
                }
                if (createdBus) {
                    buses.erase(key);
                    frontendOwner.erase(frontend);
                }
                if (createdBus) stopBus(bus);
                error = std::string("cannot start shared DVB subscriber thread: ") + ex.what();
                return false;
            }

            streamBus[streamId] = key;

            std::cerr << "SHARED DVB subscriber added stream=" << streamId
                      << " frontend=" << frontend
                      << " subscribers=";
            {
                std::lock_guard<std::mutex> busLock(bus->mutex);
                std::cerr << bus->subscribers.size();
            }
            std::cerr << " keep_warm=" << (bus->keepWarmOnIdle ? 1 : 0)
                      << std::endl;
        }

        return true;
    }

    DvbNitInfo nitInfo(int adapter, int frontend) const {
        const std::string frontendId = std::to_string(adapter)+":"+std::to_string(frontend);
        std::lock_guard<std::mutex> lock(mutex);
        const auto owner = frontendOwner.find(frontendId);
        if (owner == frontendOwner.end()) return {};
        const auto bus = buses.find(owner->second);
        if (bus == buses.end() || !bus->second || !bus->second->nit) return {};
        return bus->second->nit->snapshot();
    }

    bool warmStandby(
        const LinuxDvbTuneConfig& requested,
        std::string& error) {
        error.clear();
        LinuxDvbTuneConfig tune = requested;
        tune.pids = "8192";
        const std::string key = sharedDvbTransponderKey(tune);
        const std::string frontend = frontendKey(tune);

        std::lock_guard<std::mutex> lock(mutex);

        auto owner = frontendOwner.find(frontend);
        if (owner != frontendOwner.end() && owner->second != key) {
            const std::string oldKey = owner->second;
            auto oldBusIt = buses.find(oldKey);
            std::shared_ptr<Bus> oldBus;
            bool busy = false;
            if (oldBusIt != buses.end()) {
                oldBus = oldBusIt->second;
                if (oldBus) {
                    std::lock_guard<std::mutex> busLock(oldBus->mutex);
                    busy = !oldBus->subscribers.empty();
                }
            }
            if (busy) {
                error =
                    "DVB frontend adapter" + std::to_string(tune.adapter) +
                    "/frontend" + std::to_string(tune.frontend) +
                    " has active service consumers";
                return false;
            }
            if (oldBusIt != buses.end()) buses.erase(oldBusIt);
            frontendOwner.erase(owner);
            if (oldBus) {
                std::cerr << "SHARED DVB STANDBY prewarm-retune frontend="
                          << frontend << " old_key=" << oldKey
                          << " new_key=" << key << std::endl;
                stopBus(oldBus);
            }
        }

        const auto existing = buses.find(key);
        if (existing != buses.end()) {
            auto bus = existing->second;
            if (bus && bus->running.load(std::memory_order_acquire)) {
                bus->keepWarmOnIdle = true;
                return true;
            }
            if (bus) stopBus(bus);
            buses.erase(existing);
            const auto staleOwner = frontendOwner.find(frontend);
            if (staleOwner != frontendOwner.end() && staleOwner->second == key) {
                frontendOwner.erase(staleOwner);
            }
        }

        auto bus = std::make_shared<Bus>();
        bus->key = key;
        bus->frontend = frontend;
        bus->tune = tune;
        bus->nit = std::make_unique<DvbNitMonitor>(tune.frequencyKHz, tune.polarity);
        bus->keepWarmOnIdle = true;
        if (!bus->input.open(tune, error)) {
            return false;
        }
        bus->running.store(true, std::memory_order_release);
        try {
            bus->reader = std::thread([bus] { runBus(bus); });
        } catch (const std::exception& ex) {
            bus->running.store(false, std::memory_order_release);
            bus->input.close();
            error = std::string("cannot start shared DVB standby thread: ") + ex.what();
            return false;
        }
        buses[key] = bus;
        frontendOwner[frontend] = key;
        return true;
    }

    void unsubscribe(const std::string& streamId) noexcept {
        std::shared_ptr<Bus> bus;
        std::shared_ptr<Subscriber> subscriber;
        bool stopSource = false;
        bool standby = false;
        std::string key;
        std::string frontend;

        {
            std::lock_guard<std::mutex> lock(mutex);
            const auto stream = streamBus.find(streamId);
            if (stream == streamBus.end()) return;

            key = stream->second;
            streamBus.erase(stream);

            const auto found = buses.find(key);
            if (found == buses.end()) return;
            bus = found->second;
            frontend = bus->frontend;

            {
                std::lock_guard<std::mutex> busLock(bus->mutex);
                const auto item = bus->subscribers.find(streamId);
                if (item != bus->subscribers.end()) {
                    subscriber = item->second;
                    bus->subscribers.erase(item);
                }
                int effectiveJitter = 0;
                for (const auto& entry : bus->subscribers)
                    effectiveJitter = std::max(effectiveJitter, entry.second->jitterMs);
                bus->jitterMs.store(effectiveJitter, std::memory_order_release);
                if (bus->subscribers.empty()) {
                    standby = bus->keepWarmOnIdle &&
                        bus->running.load(std::memory_order_acquire);
                    stopSource = !standby;
                }
            }

            // Only buses explicitly marked warm (OnDemand/prewarm) survive with
            // zero subscribers. Online services retain the historical behavior:
            // the last subscriber closes dvr/frontend ownership immediately.
            if (stopSource) {
                buses.erase(key);
                const auto owner = frontendOwner.find(frontend);
                if (owner != frontendOwner.end() && owner->second == key) {
                    frontendOwner.erase(owner);
                }
            }
        }

        stopSubscriber(subscriber);

        std::size_t remaining = 0;
        if (bus) {
            std::lock_guard<std::mutex> busLock(bus->mutex);
            remaining = bus->subscribers.size();
        }
        std::cerr << "SHARED DVB subscriber removed stream=" << streamId
                  << " frontend=" << frontend
                  << " subscribers=" << remaining
                  << std::endl;

        if (standby) {
            std::cerr << "SHARED DVB STANDBY frontend=" << frontend
                      << " key=" << key
                      << " subscribers=0 transport_drain=1 service_pipeline=detached"
                      << std::endl;
        }

        if (stopSource) stopBus(bus);
    }

    void stopAll() noexcept {
        std::vector<std::shared_ptr<Bus>> allBuses;
        std::vector<std::shared_ptr<Subscriber>> allSubscribers;
        {
            std::lock_guard<std::mutex> lock(mutex);
            for (const auto& [key, bus] : buses) {
                (void)key;
                allBuses.push_back(bus);
                std::lock_guard<std::mutex> busLock(bus->mutex);
                for (const auto& [id, subscriber] : bus->subscribers) {
                    (void)id;
                    allSubscribers.push_back(subscriber);
                }
                bus->subscribers.clear();
            }
            buses.clear();
            streamBus.clear();
            frontendOwner.clear();
        }

        for (const auto& subscriber : allSubscribers) {
            stopSubscriber(subscriber);
        }
        for (const auto& bus : allBuses) {
            stopBus(bus);
        }
    }
};

SharedDvbInputPool::SharedDvbInputPool()
    : impl_(std::make_unique<Impl>()) {}

SharedDvbInputPool::~SharedDvbInputPool() {
    stopAll();
}

bool SharedDvbInputPool::subscribe(
    const std::string& streamId,
    const LinuxDvbTuneConfig& config,
    DataCallback onData,
    FinishCallback onFinish,
    std::string& error,
    bool keepWarmOnIdle,
    std::shared_ptr<SharedDvbPidAdmission> pidAdmission) {
    return impl_->subscribe(
        streamId, config, std::move(onData), std::move(onFinish), error,
        keepWarmOnIdle, std::move(pidAdmission));
}

DvbNitInfo SharedDvbInputPool::nitInfo(int adapter, int frontend) const {
    return impl_ ? impl_->nitInfo(adapter, frontend) : DvbNitInfo{};
}

bool SharedDvbInputPool::warmStandby(
    const LinuxDvbTuneConfig& config,
    std::string& error) {
    return impl_->warmStandby(config, error);
}

void SharedDvbInputPool::unsubscribe(const std::string& streamId) noexcept {
    impl_->unsubscribe(streamId);
}

void SharedDvbInputPool::stopAll() noexcept {
    if (impl_) impl_->stopAll();
}

} // namespace dvbstreamer5::media::network
