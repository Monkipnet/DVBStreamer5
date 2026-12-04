#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <deque>
#include "media/ObserverDtsReserveWindow.h"

namespace dvbstreamer5::media::mpegts {
// Native single-audio SPTS only. Original queue positions remain stable;
// early emitted packets are retired at their original positions later.
class ObserverAudioPriority {
public:
    using Packet = std::array<std::uint8_t,188>;
    static constexpr std::uint64_t kNone = ~std::uint64_t{0};
    static constexpr std::uint64_t kWrap = (1ULL<<33U)*300ULL;
    static std::uint16_t pid(const Packet& p) noexcept {
        return static_cast<std::uint16_t>(((p[1]&31U)<<8U)|p[2]);
    }
    void enqueue(const Packet& p, std::uint64_t index) {
        if (disabled_) return;
        const bool adaptation = (p[3]&0x20U)!=0;
        const bool flags = adaptation && p[4]>=1 && p[4]<=183;
        if (flags && (p[5]&0x80U)) {
            barrier_=index; valid_=false;
        }
        const bool payload = (p[3]&0x10U)!=0;
        const std::size_t offset=adaptation?5U+p[4]:4U;
        const auto id=pid(p);
        bool start=false;
        std::uint64_t ticks=0;
        if (payload && (p[1]&0x40U) && !(p[1]&0x80U) && !(p[3]&0xc0U) && offset<=p.size() && p.size()-offset>=14) {
            const auto* q=p.data()+offset;
            if (q[0]==0 && q[1]==0 && q[2]==1 && q[3]>=0xc0 && q[3]<=0xdf) {
                if (known_ && id!=pid_) {disabled_=true; entries_.clear(); return;}
                if (!known_) {known_=true;pid_=id;barrier_=index;}
                const auto f=q[7]&0xc0U;
                const std::size_t bytes=f==0xc0U?10U:5U;
                if ((q[6]&0xc0U)==0x80U && (f==0x80U || f==0xc0U) && q[8]>=bytes && p.size()-offset>=9U+bytes) {
                    const auto* t=q+(f==0xc0U?14U:9U);
                    if ((t[0]>>4U)==(f==0xc0U?1U:2U) && (t[0]&t[2]&t[4]&1U)) {
                        const auto dts=(std::uint64_t(t[0]&14U)<<29U)|(std::uint64_t(t[1])<<22U)|
                            (std::uint64_t(t[2]&0xfeU)<<14U)|(std::uint64_t(t[3])<<7U)|(t[4]>>1U);
                        ticks=dts*300ULL;start=true;
                    }
                }
            }
        }
        if (!known_ || id!=pid_) return;
        if (p[1]&0x40U) {valid_=start; dts_=ticks;}
        const bool safe=valid_ && payload && !(p[1]&0x80U) && !(p[3]&0xc0U) && offset<p.size() &&
            !(flags && (p[5]&0x90U));
        // Include even ineligible packets: never overtake an earlier packet of
        // this PID, including adaptation-only and malformed PES packets.
        entries_.push_back({index,dts_,safe});
        if (!safe) valid_=false;
    }
    void retireBefore(std::uint64_t head) noexcept {
        while (!entries_.empty() && entries_.front().index<head) entries_.pop_front();
    }
    std::uint64_t choose(std::uint64_t head,std::uint64_t pcr,std::uint64_t bitrate) noexcept {
        retireBefore(head);
        if (disabled_ || entries_.empty() || head<=barrier_ || bitrate==0) return kNone;
        const auto& e=entries_.front();
        if (!e.safe || e.index<=head || e.index-head>bitrate/1504ULL) return kNone;
        const auto forward=(e.ticks+kWrap-pcr%kWrap)%kWrap;
        const auto lead=forward<kWrap/2?static_cast<std::int64_t>(forward):-static_cast<std::int64_t>(kWrap-forward);
        // 100 ms decode lead target; severely inconsistent clocks are not
        // a license to move data arbitrarily far in the original stream.
        if (lead>2700000LL || lead< -27000000LL) return kNone;
        return e.index;
    }
    // Require a complete earliest queued audio timestamp group and
    // check its last original position, including interleaved video.
    // Unknown, incomplete or malformed lookahead fails closed.
    bool reserveFits(std::uint64_t head, std::uint64_t now,
                     std::uint64_t bitrate,
                     std::uint64_t minLeadUs = 50000ULL) const noexcept {
        if (disabled_ || entries_.empty() || head <= barrier_) return false;
        const auto& first = entries_.front();
        if (!first.safe || first.index < head) return false;
        auto last = first.index;
        unsigned inspected = 0;
        for (const auto& e : entries_) {
            if (++inspected > 512 || !e.safe || e.index < head) return false;
            if (e.ticks != first.ticks) {
                if (ObserverDtsReserveWindow::delta(e.ticks, first.ticks) <= 0) return false;
                return ObserverDtsReserveWindow::fits(now, first.ticks,
                    last - head + 1, bitrate, minLeadUs);
            }
            last = e.index;
        }
        return false;
    }
    void emittedEarly(std::uint64_t index) noexcept {
        if (!entries_.empty() && entries_.front().index==index) entries_.pop_front();
    }
private:
    struct Entry {std::uint64_t index,ticks;bool safe;};
    std::deque<Entry> entries_;
    bool known_=false, valid_=false, disabled_=false;
    std::uint16_t pid_=0;
    std::uint64_t dts_=0,barrier_=0;
};
} // namespace dvbstreamer5::media::mpegts
