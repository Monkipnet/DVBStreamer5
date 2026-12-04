#pragma once

#include "media/TransportStream.h"
#include <cstdint>
#include <cstddef>
#include <string_view>

namespace dvbstreamer5::media::mpegts {

// Conservative default-on gate. Accept only a complete, current, CRC-valid
// single-section PAT with one program and its matching single-packet PMT.
// Unproven/multipart PSI is passed through, not guessed. This gate never
// modifies PSI; the normalizer additionally rejects multiple observed PCR PIDs.
class CopyCbrProgramProof {
public:
    static bool enabled(std::string_view id,const char* selector) noexcept {
        if(id.empty()) return false;
        if(!selector) return true;
        std::string_view rest(selector);
        while(!rest.empty()){
            const auto comma=rest.find(',');
            if(rest.substr(0,comma)==id)return true;
            if(comma==std::string_view::npos)break;
            rest.remove_prefix(comma+1);
        }
        return false;
    }

    // Returns true if the current reference/bracket must be invalidated.
    bool observe(const Packet& p,std::uint64_t slot,std::uint64_t bitrate) noexcept {
        const auto pid=static_cast<std::uint16_t>(((p[1]&31U)<<8U)|p[2]);
        bool changed=false;
        const auto ttl=bitrate*2ULL/1504ULL;
        if(patValid_ && slot-patSlot_>ttl){ patValid_=pmtValid_=false;changed=true; }
        if(pmtValid_ && slot-pmtSlot_>ttl){ pmtValid_=false;changed=true; }
        if(pid!=0 && (!patValid_ || pid!=pmtPid_))return changed;
        if(!(p[1]&0x40U))return changed;
        std::size_t n=0;
        const auto* s=section(p,n);
        if(pid==0){
            std::uint16_t program=0,pm=0x1fff;
            unsigned count=0;
            if(s && s[0]==0 && n>=12 && (n-12)%4==0){
                for(std::size_t i=8;i<n-4;i+=4){
                    const auto pr=static_cast<std::uint16_t>((s[i]<<8U)|s[i+1]);
                    if(!pr)continue;
                    ++count;program=pr;pm=static_cast<std::uint16_t>(((s[i+2]&31U)<<8U)|s[i+3]);
                }
            }
            if(count!=1 || pm<0x20 || pm>=0x1fff){
                changed=changed||patValid_||pmtValid_;patValid_=pmtValid_=false;return changed;
            }
            if(!patValid_ || program_!=program || pmtPid_!=pm ||
                patVersion_!=(s[5]&0x3eU)){
                changed=true;pmtValid_=false;
            }
            program_=program;pmtPid_=pm;patVersion_=s[5]&0x3eU;patValid_=true;patSlot_=slot;
        }else{
            const bool valid=s && s[0]==2 && n>=16 &&
                ((s[3]<<8U)|s[4])==program_ &&
                12U+(((s[10]&15U)<<8U)|s[11])<=n-4;
            const auto ref=valid?static_cast<std::uint16_t>(((s[8]&31U)<<8U)|s[9]):std::uint16_t{0x1fff};
            if(!valid || ref<0x20 || ref>=0x1fff){
                changed=changed||pmtValid_;pmtValid_=false;return changed;
            }
            changed=changed||!pmtValid_||pcrPid_!=ref||pmtVersion_!=(s[5]&0x3eU);
            pcrPid_=ref;pmtVersion_=s[5]&0x3eU;pmtValid_=true;pmtSlot_=slot;
        }
        return changed;
    }
    bool confirmed() const noexcept { return patValid_&&pmtValid_; }
    bool matches(std::uint16_t pid) const noexcept {return confirmed()&&pid==pcrPid_;}
    static std::uint32_t crc(const std::uint8_t* s,std::size_t n) noexcept {
        std::uint32_t c=0xffffffffU;
        while(n--){c^=std::uint32_t(*s++)<<24U;for(unsigned i=0;i<8;++i)c=(c&0x80000000U)?(c<<1U)^0x04c11db7U:c<<1U;}
        return c;
    }
private:
    static const std::uint8_t* section(const Packet& p,std::size_t& n) noexcept {
        if(p[0]!=0x47||(p[1]&0x80U)||(p[3]&0xc0U)||!(p[3]&0x10U))return nullptr;
        std::size_t off=4;
        if(p[3]&0x20U){off+=1U+p[4];if(off>=p.size())return nullptr;}
        off+=1U+p[off]; // pointer_field
        if(off+8>p.size())return nullptr;
        const auto* s=p.data()+off;
        n=3U+(((s[1]&15U)<<8U)|s[2]);
        if(!(s[1]&0x80U)||n<12||n>p.size()-off||!(s[5]&1U)||s[6]||s[7]||crc(s,n))return nullptr;
        return s;
    }
    bool patValid_=false,pmtValid_=false;
    std::uint16_t program_=0,pmtPid_=0x1fff,pcrPid_=0x1fff;
    std::uint8_t patVersion_=0,pmtVersion_=0;
    std::uint64_t patSlot_=0,pmtSlot_=0;
};

} // namespace dvbstreamer5::media::mpegts
