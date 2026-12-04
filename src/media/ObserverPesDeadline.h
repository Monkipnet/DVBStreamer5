#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include "media/ObserverDtsReserveWindow.h"

namespace dvbstreamer5::media::mpegts {

// V653 diagnostic for native SPTS only. Count original TS packets in each
// PES and evaluate its first/last payload arrival against the output PCR
// clock. A video PES may have zero length; finalize on the next PES on its
// PID, using the saved last-payload time, NOT the next PES arrival time.
class ObserverPesDeadline {
public:
    using TsPacket = std::array<std::uint8_t, 188>;
    struct Stats {
        std::uint64_t completed = 0, late = 0, maxTsBytes = 0;
        std::int64_t minStartUs = 0, minEndUs = 0;
    };
    const Stats& video() const noexcept { return stats_[0]; }
    const Stats& audio() const noexcept { return stats_[1]; }
    void resetOpen() noexcept { tracks_ = {}; recent_ = {}; packetLeadValid_ = false; }
    bool recentVideoSafe(std::uint64_t now, std::int64_t minUs) const noexcept {
        return recent_[0].safe(now, minUs);
    }
    bool recentAudioSafe(std::uint64_t now, std::int64_t minUs) const noexcept {
        return recent_[1].safe(now, minUs);
    }
    bool openVideoFits(std::uint64_t now, std::uint64_t packets,
                       std::uint64_t bitrate,
                       std::uint64_t minLeadUs = 50000ULL) const noexcept {
        return tracks_[0].active &&
            ObserverDtsReserveWindow::fits(now, tracks_[0].dtsTicks, packets, bitrate, minLeadUs);
    }
    bool packetLeadValid() const noexcept { return packetLeadValid_; }
    std::int64_t packetLeadUs() const noexcept { return packetLeadUs_; }

    void observe(const TsPacket& p, std::uint64_t pcr) noexcept {
        packetLeadValid_ = false;
        if (p[0] != 0x47 || (p[1] & 0x80U) || (p[3] & 0xc0U) || !(p[3] & 0x10U)) return;
        std::size_t offset = 4;
        if (p[3] & 0x20U) offset += 1U + p[4];
        if (offset >= p.size()) return;
        const auto pid = static_cast<std::uint16_t>(((p[1] & 0x1fU) << 8U) | p[2]);
        if (p[1] & 0x40U) {
            for (std::size_t i = 0; i < tracks_.size(); ++i)
                if (tracks_[i].active && tracks_[i].pid == pid) finish(i);
            if (p.size() - offset < 14 || p[offset] != 0 || p[offset+1] != 0 || p[offset+2] != 1) return;
            const auto id = p[offset+3];
            const bool video = id >= 0xe0 && id <= 0xef;
            const bool audio = (id >= 0xc0 && id <= 0xdf) || id == 0xbd;
            if (!video && !audio) return;
            if ((p[offset+6] & 0xc0U) != 0x80U) return;
            const auto flags = p[offset+7] & 0xc0U;
            const std::size_t header = flags == 0xc0U ? 10 : 5;
            if ((flags != 0xc0U && flags != 0x80U) || p[offset+8] < header || p.size() - offset < 9 + header) return;
            const auto* ts = p.data() + offset + (flags == 0xc0U ? 14 : 9);
            if ((ts[0] >> 4U) != (flags == 0xc0U ? 1U : 2U) || !(ts[0] & ts[2] & ts[4] & 1U)) return;
            const std::uint64_t dts = (std::uint64_t(ts[0] & 0x0eU) << 29U) |
                (std::uint64_t(ts[1]) << 22U) | (std::uint64_t(ts[2] & 0xfeU) << 14U) |
                (std::uint64_t(ts[3]) << 7U) | (ts[4] >> 1U);
            const std::size_t kind = video ? 0 : 1;
            // A different PID in this kind starts a new native SPTS track.
            auto& t = tracks_[kind];
            t = {true, pid, dts * 300ULL, 0, lead(dts * 300ULL, pcr), 0};
        }
        for (auto& t : tracks_) {
            if (!t.active || t.pid != pid) continue;
            ++t.packets;
            t.endUs = lead(t.dtsTicks, pcr);
            t.endPcr = pcr;
            packetLeadValid_ = true;
            packetLeadUs_ = t.endUs;
        }
    }

private:
    static constexpr std::uint64_t kWrap = (1ULL << 33U) * 300ULL;
    struct Track {
        bool active = false;
        std::uint16_t pid = 0;
        std::uint64_t dtsTicks = 0, packets = 0;
        std::int64_t startUs = 0, endUs = 0;
        std::uint64_t endPcr = 0;
    };
    static std::int64_t lead(std::uint64_t dts, std::uint64_t pcr) noexcept {
        const auto forward = (dts % kWrap + kWrap - pcr % kWrap) % kWrap;
        const auto delta = forward < kWrap / 2ULL ? static_cast<std::int64_t>(forward)
            : -static_cast<std::int64_t>(kWrap - forward);
        return delta / 27LL;
    }
    void finish(std::size_t i) noexcept {
        auto& t = tracks_[i];
        auto& s = stats_[i];
        if (t.packets != 0) {
            if (s.completed == 0 || t.startUs < s.minStartUs) s.minStartUs = t.startUs;
            if (s.completed == 0 || t.endUs < s.minEndUs) s.minEndUs = t.endUs;
            if (t.packets * 188ULL > s.maxTsBytes) s.maxTsBytes = t.packets * 188ULL;
            if (t.endUs < 0) ++s.late;
            ++s.completed;
            recent_[i].record(t.endUs, t.endPcr);
        }
        t = {};
    }
    bool packetLeadValid_ = false;
    std::int64_t packetLeadUs_ = 0;
    std::array<Track, 2> tracks_{};
    std::array<Stats, 2> stats_{};
    std::array<ObserverDtsReserveWindow::Recent, 2> recent_{};
};

} // namespace dvbstreamer5::media::mpegts
