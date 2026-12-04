#pragma once
#include "media/CopyCbrProgramProof.h"
#include <cstdint>

namespace dvbstreamer5::media::mpegts {

// Experimental V666: clock on released CBR slots (including inserted PCR).
// No packet relocation, no PES edits. Conservative latched fallback; a
// discontinuity is signalled on the next valid original reference PCR.
// Explicit per-stream opt-in only. Does not establish T-STD conformance.
class CopyCbrPrecisionClock {
public:
    static constexpr std::uint64_t kHz=27000000ULL, kWrap=(1ULL<<33U)*300ULL;
    static constexpr std::uint64_t kPhaseLimit=kHz/100ULL; // 10 ms
    explicit CopyCbrPrecisionClock(std::uint64_t rate):rate_(rate){}
    bool active() const noexcept {return anchored_&&!guard_;}
    bool guarded() const noexcept {return guard_;}
    std::uint64_t rewritten() const noexcept {return rewritten_;}
    std::uint64_t maxPhaseTicks() const noexcept {return maxPhase_;}
    std::uint64_t fallbackSignals() const noexcept {return signals_;}
    void process(Packet& p,std::uint64_t slot) noexcept {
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
            if(anchored_ && (changed || !proof_.confirmed() || !valid ||
                (id!=0x1fff && (p[3]&0xc0U)) ||
                (pcr && id!=ref_) || slot<lastSlot_ ||
                elapsed(slot-lastSlot_)>kHz*60ULL/1000ULL)) trip();
            if(!guard_ && proof_.confirmed() && proof_.matches(id) && valid){
                if(disc || (adaptation && p[4]>0 && (p[5]&0x10U) && !pcr)){
                    if(anchored_) trip();
                    else haveCc_=false;
                }
                const auto cc=static_cast<std::uint8_t>(p[3]&15U);
                if(!guard_ && haveCc_ && cc!=static_cast<std::uint8_t>((cc_+(payload?1U:0U))&15U)){
                    if(anchored_) trip();
                    else haveCc_=false;
                }
                if(payload){cc_=cc;haveCc_=true;}
                if(!guard_ && pcr && haveCc_){
                    if(!anchored_){
                        anchored_=true;ref_=id;anchorSlot_=lastSlot_=slot;
                        anchorTicks_=lastSource_=source;
                    }else{
                        const auto step=(source+kWrap-lastSource_)%kWrap;
                        const auto candidate=(anchorTicks_+elapsed(slot-anchorSlot_)%kWrap)%kWrap;
                        const auto forward=(candidate+kWrap-source)%kWrap;
                        const auto phase=forward<kWrap/2?forward:kWrap-forward;
                        if(phase>maxPhase_)maxPhase_=phase;
                        if(!step || step>kHz*60ULL/1000ULL || slot<=lastSlot_ || phase>kPhaseLimit)trip();
                        else{
                            lastSource_=source;lastSlot_=slot;
                            if(candidate!=source){write(p,candidate);++rewritten_;}
                        }
                    }
                }
            }
        }
        if(guard_ && pendingSignal_ && pcr && id==ref_){
            p[5]|=0x80U;pendingSignal_=false;++signals_;
        }
    }
private:
    std::uint64_t elapsed(std::uint64_t slots) const noexcept {
        return static_cast<std::uint64_t>(static_cast<unsigned __int128>(slots)*1504ULL*kHz/rate_);
    }
    void trip() noexcept {guard_=true;pendingSignal_=rewritten_!=0;}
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
    bool anchored_=false,guard_=false,pendingSignal_=false,haveCc_=false;
    std::uint16_t ref_=0x1fff;
    std::uint8_t cc_=0;
    std::uint64_t anchorSlot_=0,anchorTicks_=0,lastSlot_=0,lastSource_=0;
    std::uint64_t rewritten_=0,maxPhase_=0,signals_=0;
};
} // namespace dvbstreamer5::media::mpegts
