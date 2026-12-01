#pragma once
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace dvbstreamer5::media::hls {
// The writer owns all disk operations. The producer never waits for disk,
// even on overflow. Fail closed for this HLS output, never drop a middle
// chunk and continue publishing a corrupt transport. Accepted chunks drain.
class AsyncHlsInput {
public:
    using Data = std::vector<std::uint8_t>;
    using Push = std::function<bool(const Data&)>;
    using Action = std::function<bool()>;
    using Finish = std::function<void()>;
    explicit AsyncHlsInput(std::size_t maxBytes = 4U * 1024U * 1024U)
        : maxBytes_(maxBytes) {}
    ~AsyncHlsInput() { stop(); }
    AsyncHlsInput(const AsyncHlsInput&) = delete;
    AsyncHlsInput& operator=(const AsyncHlsInput&) = delete;

    void start(Push push, Action switchSource, Finish finish) {
        std::lock_guard<std::mutex> lifecycle(lifecycleMutex_);
        stopLocked();
        std::lock_guard<std::mutex> lock(mutex_);
        error_.clear();
        accepting_ = true;
        try {
            worker_ = std::thread([this, push = std::move(push),
                                   switchSource = std::move(switchSource),
                                   finish = std::move(finish)] {
                run(push, switchSource, finish);
            });
        } catch (...) {
            accepting_ = false;
            throw;
        }
    }
    bool submit(const std::uint8_t* data, std::size_t size) {
        if (!data || !size) return false;
        std::lock_guard<std::mutex> lock(mutex_);
        if (!accepting_) return false;
        // Count the in-flight chunk too; bound metadata as well as payload.
        if (size > maxBytes_ - bytes_ || queue_.size() >= 4096U) {
            closeLocked("HLS writer queue exhausted");
            return false;
        }
        queue_.push_back(Item{Data(data, data + size), {}});
        bytes_ += size;
        cv_.notify_one();
        return true;
    }
    // Lifecycle caller only. Ordered barrier preserves old-source data and
    // EXT-X-DISCONTINUITY before a new producer starts.
    bool sourceSwitched() {
        auto result = std::make_shared<std::promise<bool>>();
        auto done = result->get_future();
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (!accepting_) return false;
            if (queue_.size() >= 4096U) {
                closeLocked("HLS writer control queue exhausted");
                return false;
            }
            queue_.push_back(Item{{}, result});
            cv_.notify_one();
        }
        return done.get();
    }
    void stop() noexcept {
        std::lock_guard<std::mutex> lifecycle(lifecycleMutex_);
        stopLocked();
    }
    bool accepting() const noexcept {
        std::lock_guard<std::mutex> lock(mutex_);
        return accepting_;
    }
    std::string error() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return error_;
    }
private:
    void stopLocked() noexcept {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            accepting_ = false;
            cv_.notify_all();
        }
        if (worker_.joinable()) worker_.join();
    }
    struct Item { Data data; std::shared_ptr<std::promise<bool>> control; };
    void closeLocked(const char* error) {
        if (error_.empty()) error_ = error;
        accepting_ = false;
        cv_.notify_all();
    }
    void run(const Push& push, const Action& switchSource, const Finish& finish) {
        for (;;) {
            Item item;
            {
                std::unique_lock<std::mutex> lock(mutex_);
                cv_.wait(lock, [this] { return !queue_.empty() || !accepting_; });
                if (queue_.empty()) break;
                item = std::move(queue_.front());
                queue_.pop_front();
            }
            bool ok = false;
            try {
                ok = item.control ? switchSource() : push(item.data);
            } catch (...) {
                ok = false;
            }
            {
                std::lock_guard<std::mutex> lock(mutex_);
                bytes_ -= item.data.size();
                if (!ok) {
                    closeLocked("HLS writer operation failed");
                    for (auto& pending : queue_)
                        if (pending.control) pending.control->set_value(false);
                    queue_.clear();
                    bytes_ = 0;
                }
            }
            if (item.control) item.control->set_value(ok);
            if (!ok) break;
        }
        finish();
    }
    const std::size_t maxBytes_;
    std::mutex lifecycleMutex_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::deque<Item> queue_;
    std::size_t bytes_ = 0;
    bool accepting_ = false;
    std::string error_;
    std::thread worker_;
};
}
