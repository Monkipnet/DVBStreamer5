#pragma once
#include <cstdint>

namespace dvbstreamer5::media::mpegts {
// Additional reservation is a bounded loan, not a higher transport rate.
// Pay back only on an actual NULL output while useful media is queued.
class ObserverPcrReserve {
public:
    static constexpr std::uint64_t kMaxDebt = 16; // legacy V659/V660 API
    static constexpr std::uint64_t kDynamicMaxDebt = 128;
    static constexpr std::uint64_t kDynamicMaxDebtMs = 40;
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
    struct Plan { Block block; std::uint64_t limit; };
    // Current debt is already reflected in FIFO occupancy and physical PCR.
    // Project only additional slots, including the one about to be borrowed.
    // An EWMA spike is not a veto: capacity is bounded by queue headroom,
    // physical time, absolute debt and fresh deadline estimates instead.
    template<class Fits>
    Plan plan(std::uint64_t rate, std::uint64_t target, std::uint64_t bytes,
              Fits fits) const noexcept {
        if (!rate || target <= kExtraRate) return {Block::Rate, 0};
        if (!bytes || bytes >= kQueueLimit) return {Block::Queue, 0};
        const auto timeCap = static_cast<std::uint64_t>(
            static_cast<unsigned __int128>(target) * kDynamicMaxDebtMs / 1504000ULL);
        const auto hard = timeCap < kDynamicMaxDebt ? timeCap : kDynamicMaxDebt;
        if (debt_ >= hard) return {Block::Credit, hard};
        const auto room = (kQueueLimit - bytes - 1) / 188;
        if (!room) return {Block::Queue, 0};
        auto extra = hard - debt_;
        if (room < extra) extra = room;
        for (; extra; extra /= 2) {
            if (fits(extra)) return {Block::None, debt_ + extra};
        }
        return {Block::Deadline, 0};
    }
    void borrow(std::uint64_t limit = kMaxDebt) noexcept {
        if (debt_ < limit && debt_ < kDynamicMaxDebt) {
            ++debt_; ++borrowed_;
            if (debt_ > peakDebt_) peakDebt_ = debt_;
        }
    }
    void repay(bool queued) noexcept {
        if (queued && debt_ != 0) --debt_;
    }
    std::uint64_t debt() const noexcept { return debt_; }
    std::uint64_t borrowed() const noexcept { return borrowed_; }
    std::uint64_t peakDebt() const noexcept { return peakDebt_; }
private:
    std::uint64_t debt_ = 0, borrowed_ = 0, peakDebt_ = 0;
};
} // namespace dvbstreamer5::media::mpegts
