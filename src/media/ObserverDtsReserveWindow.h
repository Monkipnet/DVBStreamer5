#pragma once
#include <cstdint>

namespace dvbstreamer5::media::mpegts {
// Output-PCR-domain freshness and conservative FIFO transport estimate.
// This is not a decoder-buffer model or a guarantee of future pacing.
struct ObserverDtsReserveWindow {
    static constexpr std::uint64_t kHz = 27000000ULL;
    static constexpr std::uint64_t kWrap = (1ULL << 33U) * 300ULL;
    static constexpr std::int64_t delta(std::uint64_t a, std::uint64_t b) noexcept {
        const auto d = (a % kWrap + kWrap - b % kWrap) % kWrap;
        return d < kWrap / 2 ? static_cast<std::int64_t>(d) :
            -static_cast<std::int64_t>(kWrap - d);
    }
    struct Recent {
        bool valid = false;
        std::int64_t endUs = 0;
        std::uint64_t pcr = 0;
        void record(std::int64_t leadUs, std::uint64_t at) noexcept {
            valid = true; endUs = leadUs; pcr = at;
        }
        bool safe(std::uint64_t now, std::int64_t minUs) const noexcept {
            const auto age = delta(now, pcr);
            return valid && age >= 0 && age <= static_cast<std::int64_t>(kHz / 2) &&
                endUs >= minUs && endUs <= 1000000;
        }
    };
    // Include the proposed PCR slot, queued packet positions and future
    // periodic PCR overhead. Keep 50 ms minimum transport lead.
    static bool fits(std::uint64_t now, std::uint64_t dts,
                     std::uint64_t packets, std::uint64_t bitrate,
                     std::uint64_t minLeadUs = 50000ULL) noexcept {
        if (!bitrate || !packets || packets > 65536) return false;
        const auto period = bitrate * 20ULL / 1504000ULL;
        if (period < 2) return false;
        const auto extra = (packets + period - 2) / (period - 1) + 1;
        const auto time = (static_cast<unsigned __int128>(packets + extra) *
            1504ULL * kHz + bitrate - 1) / bitrate;
        const auto lead = delta(dts, now);
        return lead > 0 && lead <= static_cast<std::int64_t>(kHz) &&
            time + static_cast<unsigned __int128>(minLeadUs)*27ULL <=
                static_cast<unsigned __int128>(lead);
    }
};
} // namespace dvbstreamer5::media::mpegts
