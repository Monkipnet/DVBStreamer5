#pragma once
#include "media/TransportStream.h"
#include "media/CopyCbrProgramProof.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <string_view>

namespace dvbstreamer5::media::mpegts {

// V671: output-side PSI repetition for proven single-program UDP TS.
// Keep original packets/sections and version numbers. In CBR consume only
// existing NULL slots AFTER PCR pacing; in VBR allow at most two extra TS
// packets per 50-ms repetition (60.16 kbit/s worst-case added payload).
// Never repeat unproven, multipart, scrambled or stale PSI.
class UdpPsiRepeater {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr auto interval = std::chrono::milliseconds(50);
    static constexpr auto cbrInterval = std::chrono::milliseconds(40);
    static constexpr auto tableTtl = std::chrono::milliseconds(2500);
    static constexpr auto mediaTtl = std::chrono::milliseconds(250);
    static bool enabled() noexcept {
        const char* v = std::getenv("DVBSTREAMER5_UDP_PSI_REPEAT");
        return !v || std::string_view(v) != "0";
    }
    // V676: UDP-VBR preserves source PSI by default. Explicit opt-in
    // restores the V671 repeater for A/B; V675 per-stream veto still wins.
    // CBR uses enabled() independently and is unchanged.
    static bool vbrEnabledFor(std::string_view id) noexcept {
        if(!enabled())return false;
        const char* optIn=std::getenv("DVBSTREAMER5_VBR_PSI_REPEAT");
        if(!optIn||std::string_view(optIn)!="1")return false;
        const char* raw=std::getenv("DVBSTREAMER5_VBR_NO_PSI_REPEAT_STREAM_IDS");
        if(!raw||id.empty())return true;
        std::string_view list(raw);
        while(!list.empty()){
            const auto end=list.find_first_of(",; \t\r\n");
            if(list.substr(0,end)==id)return false;
            if(end==std::string_view::npos)break;
            list.remove_prefix(end+1);
        }
        return true;
    }
    explicit UdpPsiRepeater(bool on = enabled()) noexcept : enabled_(on) {}
    struct Stats {
        std::uint64_t patInserted=0, pmtInserted=0, noRoom=0;
        std::uint64_t patMaxGapUs=0, pmtMaxGapUs=0;
    };
    const Stats& stats() const noexcept { return stats_; }
    bool ready() const noexcept { return pat_.valid && pmt_.valid; }
    void invalidate() noexcept {
        pat_.valid = pmt_.valid = false;
        mediaSeen_ = false;
    }

    // count <= capacity. Existing packet positions and number are unchanged
    // with capacity==count. Extra capacity is allowed ONLY on VBR UDP.
    std::size_t process(Packet* packets, std::size_t count,
                        std::size_t capacity, Clock::time_point now) noexcept {
        if (!enabled_ || !packets || count > capacity) return count;
        if ((pat_.valid && now-pat_.sourceAt > tableTtl) ||
            (pmt_.valid && now-pmt_.sourceAt > tableTtl)) invalidate();
        for (std::size_t i=0;i<count;++i) observe(packets[i],now);
        if (!ready() || !mediaSeen_ || now-mediaAt_ > mediaTtl) return count;
        const auto target = capacity==count ? cbrInterval : interval;
        bool patDue = now-pat_.emitAt >= target;
        bool pmtDue = now-pmt_.emitAt >= target;
        if (!patDue && !pmtDue) return count;
        // First use existing NULL packets, preserving the physical TS grid.
        for (std::size_t i=0;i<count && (patDue||pmtDue);++i) {
            if (packets[i][0]!=kSyncByte || pid(packets[i])!=kNullPid ||
                (packets[i][1]&0x80U)) continue;
            if (patDue && (!pmtDue || pat_.emitAt <= pmt_.emitAt)) {
                repeat(pat_,packets[i],now,true); patDue=false;
            }
            else { repeat(pmt_,packets[i],now,false); pmtDue=false; }
        }
        if (patDue && count<capacity) {
            repeat(pat_,packets[count++],now,true);patDue=false;
        }
        if (pmtDue && count<capacity) {
            repeat(pmt_,packets[count++],now,false);pmtDue=false;
        }
        if (patDue||pmtDue) ++stats_.noRoom;
        return count;
    }
private:
    struct Table {
        Packet packet{};
        bool valid=false, emitted=false;
        std::uint8_t offset=0,lastCc=0;
        Clock::time_point sourceAt{},emitAt{};
    };
    static std::uint16_t pid(const Packet& p) noexcept {
        return static_cast<std::uint16_t>(((p[1]&31U)<<8U)|p[2]);
    }
    static bool sameSection(const Packet& a,const Packet& b) noexcept {
        // Qualified packets have only payload and pointer_field==0.
        return std::equal(a.begin()+4,a.end(),b.begin()+4);
    }
    static const std::uint8_t* section(const Packet& p,std::size_t& n,
                                       std::uint8_t tid) noexcept {
        if(p[0]!=kSyncByte || (p[1]&0xc0U)!=0x40U ||
           (p[3]&0xf0U)!=0x10U || p[4]!=0) return nullptr;
        const auto* s=p.data()+5;
        n=3U+(((s[1]&15U)<<8U)|s[2]);
        if(s[0]!=tid || (s[1]&0xf0U)!=0xb0U ||
           n<(tid==0?12U:16U) || n>183U ||
           (s[5]&0xc1U)!=0xc1U || s[6] || s[7] ||
           CopyCbrProgramProof::crc(s,n)!=0) return nullptr;
        // Exactly one complete section, not another table after it.
        if(!std::all_of(s+n,p.data()+p.size(),
                       [](std::uint8_t b){return b==0xffU;})) return nullptr;
        return s;
    }
    static bool descriptors(const std::uint8_t* s,std::size_t begin,
                            std::size_t end) noexcept {
        while(begin<end){
            if(end-begin<2 || s[begin+1]>end-begin-2)return false;
            begin+=2U+s[begin+1];
        }
        return true;
    }
    void record(Table& t,Clock::time_point now,bool pat) noexcept {
        if(t.emitted && now>=t.emitAt){
            auto gap=static_cast<std::uint64_t>(
                std::chrono::duration_cast<std::chrono::microseconds>(
                    now-t.emitAt).count());
            auto& maxGap=pat?stats_.patMaxGapUs:stats_.pmtMaxGapUs;
            maxGap=std::max(maxGap,gap);
        }
        t.emitAt=now;t.emitted=true;
    }
    void repeat(Table& t,Packet& dst,Clock::time_point now,bool pat) noexcept {
        dst=t.packet;
        t.offset=static_cast<std::uint8_t>((t.offset+1U)&15U);
        t.lastCc=static_cast<std::uint8_t>((t.lastCc+1U)&15U);
        dst[3]=static_cast<std::uint8_t>((dst[3]&0xf0U)|t.lastCc);
        if(pat)++stats_.patInserted;else ++stats_.pmtInserted;
        record(t,now,pat);
    }
    void observe(Packet& p,Clock::time_point now) noexcept {
        if(p[0]!=kSyncByte)return;
        const auto id=pid(p);
        if(pmt_.valid && id==pcrPid_ && !(p[1]&0x80U) &&
           (p[3]&0x30U)){
            mediaAt_=now;mediaSeen_=true;
        }
        if(id!=0 && (pmtPid_==kNullPid || id!=pmtPid_))return;
        const bool isPat=id==0;
        Table& t=isPat?pat_:pmt_;
        // Translate only PSI CC after insertion; preserve upstream CC gaps,
        // duplicates, adaptation-only semantics and every other header bit.
        const Packet source=p;
        p[3]=static_cast<std::uint8_t>((p[3]&0xf0U)|
                         (((p[3]&15U)+t.offset)&15U));
        if(p[3]&0x10U)t.lastCc=p[3]&15U;
        if(!(source[3]&0x10U) && (source[3]&0x20U) &&
           !(source[1]&0x80U) && !(source[3]&0xc0U) &&
           source[4]<=183U && (!source[4] || !(source[5]&0x80U)))return;
        std::size_t n=0;
        const auto* s=section(source,n,isPat?0:2);
        if(isPat){
            std::uint16_t sid=0,pm=kNullPid;
            unsigned programs=0;
            if(s && (n-12U)%4U==0){
                for(std::size_t i=8;i<n-4;i+=4){
                    const auto pr=static_cast<std::uint16_t>((s[i]<<8U)|s[i+1]);
                    if(!pr)continue;
                    ++programs;sid=pr;
                    pm=static_cast<std::uint16_t>(((s[i+2]&31U)<<8U)|s[i+3]);
                }
            }
            if(programs!=1 || pm<0x20U || pm>=kNullPid){
                invalidate();return;
            }
            if(!pat_.valid || !sameSection(pat_.packet,source)){
                pmt_.valid=false;mediaSeen_=false;
            }
            if(pm!=pmtPid_){pmt_=Table{};pmtPid_=pm;}
            program_=sid;
        }else{
            if(!pat_.valid || !s || ((s[3]<<8U)|s[4])!=program_){
                pmt_.valid=false;mediaSeen_=false;return;
            }
            const auto ref=static_cast<std::uint16_t>(((s[8]&31U)<<8U)|s[9]);
            std::size_t pos=12U+(((s[10]&15U)<<8U)|s[11]);
            bool valid=ref>=0x20U && ref<kNullPid && ref!=pmtPid_ &&
                       pos<=n-4 && descriptors(s,12,pos);
            while(valid && pos<n-4){
                if(n-4-pos<5){valid=false;break;}
                const std::size_t end=pos+5U+(((s[pos+3]&15U)<<8U)|s[pos+4]);
                if(end>n-4 || !descriptors(s,pos+5,end)){valid=false;break;}
                pos=end;
            }
            if(!valid){pmt_.valid=false;mediaSeen_=false;return;}
            if(!pmt_.valid || !sameSection(pmt_.packet,source))mediaSeen_=false;
            pcrPid_=ref;
        }
        t.packet=source;t.sourceAt=now;t.valid=true;
        record(t,now,isPat);
    }
    bool enabled_;
    Table pat_,pmt_;
    std::uint16_t program_=0,pmtPid_=kNullPid,pcrPid_=kNullPid;
    bool mediaSeen_=false;
    Clock::time_point mediaAt_{};
    Stats stats_{};
};
} // namespace dvbstreamer5::media::mpegts
