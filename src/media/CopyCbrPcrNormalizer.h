#pragma once

// V665: default-on for proven single-program, non-transcoded observer CBR. Delay a bounded number
// of already-paced datagrams to inspect *actual* consecutive output PCR
// positions. Replace NULL slots only; never move or rewrite source packets.
// Interpolation preserves the original clock domain, not a claim of TR101290
// PCR accuracy (original endpoints can themselves be inaccurate).
#include "media/CbrTsPacer.h"
#include "media/CbrOutputPcrSmoothingPolicy.h"
#include "media/CopyCbrProgramProof.h"
#include "media/CopyCbrPrecisionClock.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>

namespace dvbstreamer5::media::mpegts {

class CopyCbrPcrNormalizer {
public:
    static constexpr std::uint64_t kHz=27000000ULL, kWrap=(1ULL<<33U)*300ULL;
    static constexpr std::uint64_t kSlotBits=1504ULL, kDelayMs=100ULL;
    explicit CopyCbrPcrNormalizer(std::uint64_t bitrate, bool requireProgramProof = true, bool precision = false)
        : requireProgramProof_(requireProgramProof), bitrate_(std::clamp<std::uint64_t>(bitrate,100000ULL,200000000ULL)),
          delayDatagrams_((bitrate_*kDelayMs+10528000ULL-1)/10528000ULL),
          precisionEnabled_(precision && requireProgramProof), precision_(bitrate_) {}

    // After initial fill, exactly one datagram out for every datagram in.
    bool push(CbrDatagram& dg, bool timelineReady = false, bool recoveryReady = true) {
        queue_.push_back(dg);
        for (const auto& p:dg) observe(p,nextSlot_++);
        if (queue_.size()<=delayDatagrams_) return false;
        dg=queue_.front();
        queue_.pop_front();
        if (precisionEnabled_) {
            auto slot=firstSlot_;
            for (auto& p:dg) precision_.process(p,slot++,timelineReady && !mixed_,recoveryReady);
        }
        firstSlot_+=kPacketsPerCbrDatagram;
        return true;
    }
    bool precisionEnabled() const noexcept { return precisionEnabled_; }
    const CopyCbrPrecisionClock& precision() const noexcept { return precision_; }
    std::uint64_t inserted() const noexcept { return inserted_; }
    std::uint64_t skipped() const noexcept { return skipped_; }
    bool mixedPid() const noexcept { return mixed_; }
    bool programConfirmed() const noexcept { return proof_.confirmed(); }
    std::uint64_t delayDatagrams() const noexcept { return delayDatagrams_; }

private:
    static constexpr std::uint16_t kNull=0x1fff;
    struct Anchor { std::uint64_t slot=0,ticks=0; std::uint8_t cc=0; };
    struct Candidate { std::uint64_t slot=0,distance=~0ULL; std::uint8_t cc=0; };
    static std::uint16_t pid(const Packet& p) noexcept {
        return static_cast<std::uint16_t>(((p[1]&31U)<<8U)|p[2]);
    }
    static bool read(const Packet& p,std::uint64_t& ticks) noexcept {
        if (!(p[3]&0x20U)||p[4]<7U||p[4]>183U||!(p[5]&0x10U)) return false;
        const auto ext=static_cast<unsigned>((p[10]&1U)<<8U)|p[11];
        if (ext>=300U || (p[10]&0x7eU)!=0x7eU) return false;
        const auto b=(std::uint64_t(p[6])<<25U)|(std::uint64_t(p[7])<<17U)|
            (std::uint64_t(p[8])<<9U)|(std::uint64_t(p[9])<<1U)|(p[10]>>7U);
        ticks=b*300ULL+ext; return true;
    }
    Packet& at(std::uint64_t slot) noexcept {
        const auto offset=slot-firstSlot_;
        return queue_[offset/kPacketsPerCbrDatagram][offset%kPacketsPerCbrDatagram];
    }
    void resetBracket() noexcept { haveAnchor_=false; haveCc_=false; }
    void observe(const Packet& p,std::uint64_t slot) {
        if (mixed_) return;
        if (requireProgramProof_) {
            if (proof_.observe(p,slot,bitrate_)) {
                resetBracket();
                refPid_=kNull;
            }
            if (!proof_.confirmed()) return;
        }
        if (p[0]!=0x47 || (p[1]&0x80U)) { resetBracket(); return; }
        const auto id=pid(p);
        if (id==kNull) return;
        const bool adaptation=(p[3]&0x20U)!=0;
        if (!(p[3]&0x30U) || (adaptation && (p[4]>183U ||
                ((p[3]&0x10U) && p[4]>182U)))) { resetBracket(); return; }
        const bool disc=adaptation && p[4]>0 && (p[5]&0x80U);
        std::uint64_t ticks=0;
        const bool hasPcr=read(p,ticks);
        if (hasPcr && requireProgramProof_ && !proof_.matches(id)) {
            mixed_=true; resetBracket(); return;
        }
        if (hasPcr && refPid_==kNull) refPid_=id;
        if (hasPcr && id!=refPid_) { mixed_=true; resetBracket(); return; }
        if (id!=refPid_) return;
        if (disc || (adaptation && p[4]>0 && (p[5]&0x10U) && !hasPcr))
            resetBracket();
        if (p[3]&0x10U) {
            const auto cc=static_cast<std::uint8_t>(p[3]&15U);
            if (haveCc_ && cc!=((cc_+1U)&15U)) resetBracket();
            cc_=cc; haveCc_=true;
        } else if (haveCc_ && (p[3]&15U)!=cc_) {
            resetBracket();
        }
        if (!hasPcr) return;
        if (haveAnchor_ && haveCc_ && !disc) normalize(anchor_,slot,ticks);
        haveAnchor_=haveCc_;
        anchor_={slot,ticks,cc_};
    }
    void normalize(const Anchor& left,std::uint64_t right,std::uint64_t ticks) {
        if (right<=left.slot) return;
        const auto span=right-left.slot;
        const auto delta=(ticks+kWrap-left.ticks)%kWrap;
        const auto physical=static_cast<std::uint64_t>(
            static_cast<unsigned __int128>(span)*kSlotBits*kHz/bitrate_);
        const auto longest=std::max(delta,physical);
        // Healthy short brackets already meet the <=25 ms project goal.
        if (longest<=24ULL*kHz/1000ULL) return;
        const auto phase=delta>physical?delta-physical:physical-delta;
        // Never synthesize across outage, backwards jump, invalid phase,
        // released datagrams or missing lookahead. No original PCR rewrite.
        if (!delta || longest>60ULL*kHz/1000ULL ||
            phase>5ULL*kHz/1000ULL || left.slot<firstSlot_) { ++skipped_; return; }
        const auto parts=(longest+20ULL*kHz/1000ULL-1)/(20ULL*kHz/1000ULL);
        if (parts<2 || parts>3) { ++skipped_; return; }
        std::array<Candidate,2> candidates{};
        auto cc=left.cc;
        for (auto s=left.slot+1;s<right;++s) {
            const auto& p=at(s);
            const auto id=pid(p);
            if (id==refPid_ && (p[3]&0x10U)) cc=p[3]&15U;
            if (id!=kNull || p[0]!=0x47 || (p[1]&0x80U)) continue;
            for (std::uint64_t j=1;j<parts;++j) {
                const auto target=left.slot+span*j/parts;
                const auto dist=s>target?s-target:target-s;
                // At most 3ms from the intended evenly spaced PCR position.
                if (dist*kSlotBits*1000ULL>bitrate_*3ULL) continue;
                auto& c=candidates[j-1];
                if (dist<c.distance) c={s,dist,cc};
            }
        }
        for (std::uint64_t j=0;j<parts-1;++j)
            if (candidates[j].distance==~0ULL ||
                (j && candidates[j].slot<=candidates[j-1].slot)) { ++skipped_; return; }
        for (std::uint64_t j=0;j<parts-1;++j) {
            const auto& c=candidates[j];
            const auto elapsed=static_cast<std::uint64_t>(
                static_cast<unsigned __int128>(c.slot-left.slot)*delta/span);
            if (!elapsed || elapsed>=delta) { ++skipped_; return; }
        }
        for (std::uint64_t j=0;j<parts-1;++j) {
            const auto& c=candidates[j];
            const auto elapsed=static_cast<std::uint64_t>(
                static_cast<unsigned __int128>(c.slot-left.slot)*delta/span);
            CbrOutputPcrSmoothingPolicy::makeClockOnly(at(c.slot),refPid_,c.cc,
                (left.ticks+elapsed)%kWrap);
            ++inserted_;
        }
    }
    const bool requireProgramProof_;
    CopyCbrProgramProof proof_;
    const std::uint64_t bitrate_,delayDatagrams_;
    const bool precisionEnabled_;
    CopyCbrPrecisionClock precision_;
    std::deque<CbrDatagram> queue_;
    std::uint64_t firstSlot_=0,nextSlot_=0,inserted_=0,skipped_=0;
    std::uint16_t refPid_=kNull;
    Anchor anchor_{};
    std::uint8_t cc_=0;
    bool haveCc_=false,haveAnchor_=false,mixed_=false;
};

} // namespace dvbstreamer5::media::mpegts
