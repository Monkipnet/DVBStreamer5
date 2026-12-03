#pragma once
#include <cstdint>

namespace dvbstreamer5::media::mpegts {
// Additional reservation is a bounded loan, not a higher transport rate.
// Pay back only on an actual NULL output while useful media is queued.
class ObserverPcrReserve {
public:
    static constexpr std::uint64_t kMaxDebt = 16;
    static constexpr std::uint64_t kQueueLimit = 2ULL * 1024 * 1024;
    static constexpr std::uint64_t kMinLeadUs = 100000;
    static constexpr std::uint64_t kExtraRate = 75200;

    enum class Block { None, Rate, Queue, Credit, Deadline };
    Block block(std::uint64_t rate, std::uint64_t target,
                std::uint64_t bytes) const noexcept {
        if (!rate || target <= kExtraRate ||
            (rate > target && rate - target > kExtraRate)) return Block::Rate;
        if (!bytes || bytes >= kQueueLimit) return Block::Queue;
        if (debt_ >= kMaxDebt) return Block::Credit;
        return Block::None;
    }
    bool eligible(std::uint64_t rate, std::uint64_t target,
                  std::uint64_t bytes, bool bracketFits,
                  bool audioSafe, bool videoSafe) const noexcept {
        return block(rate, target, bytes) == Block::None &&
            bracketFits && audioSafe && videoSafe;
    }
    void borrow() noexcept {
        if (debt_ < kMaxDebt) { ++debt_; ++borrowed_; }
    }
    void repay(bool queued) noexcept {
        if (queued && debt_ != 0) --debt_;
    }
    std::uint64_t debt() const noexcept { return debt_; }
    std::uint64_t borrowed() const noexcept { return borrowed_; }
private:
    std::uint64_t debt_ = 0, borrowed_ = 0;
};
} // namespace dvbstreamer5::media::mpegts
