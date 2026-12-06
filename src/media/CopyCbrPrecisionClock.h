#pragma once
#include "media/CopyCbrProgramProof.h"
#include <cstdint>
#include <algorithm>

namespace dvbstreamer5::media::mpegts {

// Experimental V666: clock on released CBR slots (including inserted PCR).
// No packet relocation, no PES edits. V668 requalifies after recoverable source gaps; a
// discontinuity is signalled on the next valid reference PCR (including interpolated PCR).
// V667 default-on for eligible copy CBR; explicit allowlist or empty off.
// Does not establish T-STD conformance.
class CopyCbrPrecisionClock {
public:
    static constexpr std::uint64_t kHz=27000000ULL, kWrap=(1ULL<<33U)*300ULL;
    static constexpr std::uint64_t kPhaseLimit=kHz/100ULL; // 10 ms
    static constexpr std::uint64_t kWarmupTicks=60ULL*kHz;
    static constexpr std::int64_t kWarmupRange=8LL*kHz/1000LL;
    explicit CopyCbrPrecisionClock(std::uint64_t rate):rate_(rate?rate:1){}
    static bool enabled(std::string_view id,const char* selector) noexcept {
        return CopyCbrProgramProof::enabled(id,selector);
    }
    bool active() const noexcept {return anchored_&&!guard_;}
    bool guarded() const noexcept {return guard_;}
    std::uint64_t rewritten() const noexcept {return rewritten_;}
    std::uint64_t maxPhaseTicks() const noexcept {return maxPhase_;}
    std::uint64_t fallbackSignals() const noexcept {return signals_;}
    std::uint64_t guardTrips() const noexcept {return guardTrips_;}
    std::uint64_t recoveries() const noexcept {return recoveries_;}
    bool recovering() const noexcept {return recovering_ || (guard_&&recoverable_);}
    const char* lastGuardReason() const noexcept {return lastGuardReason_;}
    std::uint64_t warmupSeconds() const noexcept {return qualifying_?elapsed(lastSlot_-anchorSlot_)/kHz:0;}
    std::uint64_t warmupRangeUs() const noexcept {return static_cast<std::uint64_t>(maxResidual_-minResidual_)/27ULL;}
    std::uint64_t warmupResets() const noexcept {return warmupResets_;}
    const char* reason() const noexcept {return reason_;}
    void process(Packet& p,std::uint64_t slot,bool timelineReady,bool recoveryReady=true) noexcept {
        const auto id=static_cast<std::uint16_t>(((p[1]&31U)<<8U)|p[2]);
        const bool adaptation=(p[3]&0x20U)!=0;
        const bool payload=(p[3]&0x10U)!=0;
        const bool valid=p[0]==0x47 && !(p[1]&0x80U) && (p[3]&0x30U) &&
            (!adaptation || (p[4]<=183U && (!payload || p[4]<=182U)));
        const bool disc=valid&&adaptation&&p[4]>0&&(p[5]&0x80U);
        std::uint64_t source=0;
        const bool pcr=valid&&read(p,source);
        if(!guard_){
            const bool changed=proof_.observe(p,slot,rate_);
            const bool tracking=anchored_||qualifying_;
            if(!timelineReady) invalidate("waiting_timeline");
            else if(recovering_ && !recoveryReady) invalidate("waiting_reservoir");
            else if(!valid || (id!=0x1fff && (p[3]&0xc0U))) invalidate("invalid_ts");
            else if(tracking && (changed || !proof_.confirmed())) invalidate("program_change");
            else if(tracking && pcr && id!=ref_) invalidate("mixed_pcr_pid");
            else if(tracking && (slot<lastSlot_ || elapsed(slot-lastSlot_)>kHz*60ULL/1000ULL))
                invalidate("pcr_gap",true);
            if(!guard_ && timelineReady && (!recovering_||recoveryReady) && proof_.confirmed() && proof_.matches(id) &&
                valid && !(p[3]&0xc0U)){
                if(disc || (adaptation && p[4]>0 && (p[5]&0x10U) && !pcr))
                    invalidate("source_discontinuity",true);
                const auto cc=static_cast<std::uint8_t>(p[3]&15U);
                if(!guard_ && haveCc_ && cc!=static_cast<std::uint8_t>((cc_+(payload?1U:0U))&15U))
                    invalidate("reference_cc",true);
                if(payload){cc_=cc;haveCc_=true;}
                if(!guard_ && pcr && haveCc_ && !disc){
                    if(!anchored_ && !qualifying_) begin(slot,source,id);
                    else{
                        const auto step=(source+kWrap-lastSource_)%kWrap;
                        const auto candidate=(anchorTicks_+elapsed(slot-anchorSlot_)%kWrap)%kWrap;
                        const auto forward=(candidate+kWrap-source)%kWrap;
                        const auto residual=forward<kWrap/2?static_cast<std::int64_t>(forward):
                            -static_cast<std::int64_t>(kWrap-forward);
                        const auto phase=static_cast<std::uint64_t>(residual<0?-residual:residual);
                        if(!step || step>kHz*60ULL/1000ULL || slot<=lastSlot_)
                            invalidate("source_step",true);
                        else if(qualifying_){
                            minResidual_=(std::min)(minResidual_,residual);
                            maxResidual_=(std::max)(maxResidual_,residual);
                            lastSource_=source;lastSlot_=slot;
                            if(maxResidual_-minResidual_>kWarmupRange){
                                ++warmupResets_;begin(slot,source,id);
                                reason_="warmup_phase_range";
                            }else if(elapsed(slot-anchorSlot_)>=kWarmupTicks){
                                // Re-anchor ONCE to an untouched PCR after a stable window.
                                // No discontinuity or clock step at engagement.
                                qualifying_=false;anchored_=true;
                                anchorTicks_=source;anchorSlot_=slot;
                                reason_="active";
                                if(recovering_){++recoveries_;recovering_=false;}
                            }
                        }else{
                            if(phase>maxPhase_)maxPhase_=phase;
                            if(phase>kPhaseLimit)invalidate("phase_limit");
                            else{
                                lastSource_=source;lastSlot_=slot;
                                if(candidate!=source){write(p,candidate);++rewritten_;epochRewritten_=true;}
                            }
                        }
                    }
                }
            }
        }
        if(guard_ && pcr && id==ref_ && !(p[3]&0xc0U)){
            if(pendingSignal_){p[5]|=0x80U;pendingSignal_=false;++signals_;}
            // Finish the fallback on a reference PCR, never rewrite this
            // packet. Require a fresh PAT/PMT and full 60s qualification.
            // Mixed/changed programs, malformed TS and phase-limit faults
            // remain latched until stream restart.
            if(recoverable_ && timelineReady && recoveryReady){
                guard_=anchored_=qualifying_=haveCc_=false;
                epochRewritten_=false;recoverable_=false;recovering_=true;
                proof_=CopyCbrProgramProof{};
                minResidual_=maxResidual_=0;reason_="recovery_waiting_psi";
            }
        }
    }
private:
    std::uint64_t elapsed(std::uint64_t slots) const noexcept {
        return static_cast<std::uint64_t>(static_cast<unsigned __int128>(slots)*1504ULL*kHz/rate_);
    }
    void begin(std::uint64_t slot,std::uint64_t source,std::uint16_t id) noexcept {
        qualifying_=true;ref_=id;anchorSlot_=lastSlot_=slot;anchorTicks_=lastSource_=source;
        minResidual_=maxResidual_=0;reason_="warming_up";
    }
    void invalidate(const char* why,bool recoverable=false) noexcept {
        if(anchored_){
            guard_=true;pendingSignal_=epochRewritten_;recoverable_=recoverable;
            lastGuardReason_=why;++guardTrips_;
        }
        if(qualifying_)++warmupResets_;
        qualifying_=false;haveCc_=false;reason_=why;
    }
    static bool read(const Packet& p,std::uint64_t& t) noexcept {
        if(!(p[3]&0x20U)||p[4]<7U||!(p[5]&0x10U))return false;
        const auto ext=static_cast<unsigned>((p[10]&1U)<<8U)|p[11];
        if(ext>=300U||(p[10]&0x7eU)!=0x7eU)return false;
        t=((std::uint64_t(p[6])<<25U)|(std::uint64_t(p[7])<<17U)|
            (std::uint64_t(p[8])<<9U)|(std::uint64_t(p[9])<<1U)|(p[10]>>7U))*300ULL+ext;
        return true;
    }
    static void write(Packet& p,std::uint64_t t) noexcept {
        const auto b=t/300ULL,e=t%300ULL;
        p[6]=b>>25U;p[7]=b>>17U;p[8]=b>>9U;p[9]=b>>1U;
        p[10]=static_cast<std::uint8_t>((b&1U)<<7U)|0x7eU|static_cast<std::uint8_t>(e>>8U);
        p[11]=static_cast<std::uint8_t>(e);
    }
    const std::uint64_t rate_;
    CopyCbrProgramProof proof_;
    bool anchored_=false,qualifying_=false,guard_=false,pendingSignal_=false,haveCc_=false;
    bool epochRewritten_=false,recoverable_=false,recovering_=false;
    std::uint64_t guardTrips_=0,recoveries_=0;
    const char* reason_="waiting_timeline";
    const char* lastGuardReason_="none";
    std::int64_t minResidual_=0,maxResidual_=0;
    std::uint64_t warmupResets_=0;
    std::uint16_t ref_=0x1fff;
    std::uint8_t cc_=0;
    std::uint64_t anchorSlot_=0,anchorTicks_=0,lastSlot_=0,lastSource_=0;
    std::uint64_t rewritten_=0,maxPhase_=0,signals_=0;
};
} // namespace dvbstreamer5::media::mpegts
