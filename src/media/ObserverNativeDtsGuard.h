#pragma once
#include <array>
#include <cstdint>
#include <cstddef>

namespace dvbstreamer5::media::mpegts {
// Proof of available transport time, not a T-STD decoder-buffer model.
struct ObserverNativeDtsGuard {
    static constexpr std::uint64_t kHz=27000000ULL, kWrap=(1ULL<<33U)*300ULL;
    using Packet=std::array<std::uint8_t,188>;
    static std::int64_t delta(std::uint64_t a,std::uint64_t b) noexcept {
        const auto d=(a%kWrap+kWrap-b%kWrap)%kWrap;
        return d<kWrap/2?static_cast<std::int64_t>(d):-static_cast<std::int64_t>(kWrap-d);
    }
    static bool nativeVideo(const Packet& p,std::uint64_t pcr) noexcept {
        if(p[0]!=0x47 || (p[1]&0xc0U)!=0x40U || (p[3]&0xf0U)!=0x30U || p[4]<7 || p[4]>183 || (p[5]&0x90U)!=0x10U) return false;
        const std::size_t o=5U+p[4];
        if(o>p.size() || p.size()-o<14) return false;
        const auto* q=p.data()+o;
        if(q[0]!=0 || q[1]!=0 || q[2]!=1 || q[3]<0xe0 || q[3]>0xef || (q[6]&0xc0U)!=0x80U) return false;
        const auto f=q[7]&0xc0U;
        const std::size_t n=f==0xc0U?10:5;
        if((f!=0x80U && f!=0xc0U) || q[8]<n || p.size()-o<9+n) return false;
        const auto* t=q+(f==0xc0U?14:9);
        if((t[0]>>4U)!=(f==0xc0U?1U:2U) || !(t[0]&t[2]&t[4]&1U)) return false;
        const auto dts=((std::uint64_t(t[0]&14U)<<29U)|(std::uint64_t(t[1])<<22U)|(std::uint64_t(t[2]&0xfeU)<<14U)|(std::uint64_t(t[3])<<7U)|(t[4]>>1U))*300ULL;
        return delta(dts,pcr)==static_cast<std::int64_t>(kHz/2);
    }
    // Count all intervening original packets, including other PIDs and
    // already-sent audio placeholders. Reserve 20-ms PCR overhead and
    // 50 ms of decode lead. Unknown/incomplete lookahead cannot qualify.
    static bool fits(std::uint64_t now,std::uint64_t sourcePcr,std::uint64_t packets,std::uint64_t bitrate,
                     std::uint64_t minLeadUs=50000ULL) noexcept {
        if(!bitrate || !packets || packets>65536) return false;
        const auto period=bitrate*20ULL/1504000ULL;
        if(period<2) return false;
        const auto extra=(packets+period-2)/(period-1)+1;
        const auto time=(static_cast<unsigned __int128>(packets+extra)*1504ULL*kHz+bitrate-1)/bitrate;
        const auto lead=delta((sourcePcr+kHz/2)%kWrap,now);
        return lead>0 && lead<=static_cast<std::int64_t>(kHz) && time+static_cast<unsigned __int128>(minLeadUs)*27ULL<=static_cast<unsigned __int128>(lead);
    }
    // Fallback interpolation is allowed only for a recent, coherent pair.
    static bool fallbackTrusted(std::uint64_t last,std::uint64_t next,std::uint64_t now,std::uint64_t ageTicks) noexcept {
        const auto span=delta(next,last), remaining=delta(next,now);
        return ageTicks<=kHz/10 && span>0 && span<=static_cast<std::int64_t>(kHz/10) &&
            remaining>=-static_cast<std::int64_t>(kHz/50) && remaining<=static_cast<std::int64_t>(kHz/10);
    }
};
} // namespace dvbstreamer5::media::mpegts
