#pragma once
// V644: passive Linux DVB input diagnostics. No media bytes retained or changed.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <string>
#include <utility>
#ifdef __linux__
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace dvbstreamer5::inputdiag {
using U64=std::uint64_t;
inline U64 nowMs() {
    return static_cast<U64>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}
struct Selection {
    int video=-1,audio=-1,pcr=-1;
    bool enabled() const { return video>=0; }
    bool operator==(const Selection& o) const {
        return video==o.video && audio==o.audio && pcr==o.pcr;
    }
};
inline Selection select(const std::string& contents,const std::string& id) {
    if(id.empty() || id.size()>128 || id.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=std::string::npos) return {};
    std::istringstream in(contents);
    std::string line;
    while(std::getline(in,line)) {
        std::istringstream fields(line);
        std::string name,extra;
        Selection s;
        if(!(fields>>name>>s.video>>s.audio>>s.pcr) || (fields>>extra) || name!=id) continue;
        if(s.video>0 && s.video<8191 && s.audio>0 && s.audio<8191 &&
           s.pcr>0 && s.pcr<8191 && s.video!=s.audio) return s;
    }
    return {};
}
#ifdef __linux__
inline std::string path(const char* suffix) {
    return "/run/dvbstreamer5-input-diag-"+std::to_string(::getpid())+suffix;
}
inline int checkedOpen(const std::string& name,int flags) {
    const int fd=::open(name.c_str(),flags|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0) return -1;
    struct stat st{};
    if(::fstat(fd,&st)!=0 || !S_ISREG(st.st_mode) ||
       (st.st_uid!=0 && st.st_uid!=::geteuid()) || (st.st_mode&0077)) {
        ::close(fd); return -1;
    }
    return fd;
}
inline Selection load(const std::string& id) {
    const int fd=checkedOpen(path(".conf"),O_RDONLY);
    if(fd<0) return {};
    std::array<char,4097> buf{};
    const auto n=::read(fd,buf.data(),buf.size()); ::close(fd);
    return n>0 && n<=4096 ? select(std::string(buf.data(),static_cast<std::size_t>(n)),id):Selection{};
}
inline void writeLine(const std::string& line) {
    const int fd=checkedOpen(path(".log"),O_WRONLY|O_APPEND);
    if(fd<0) return;
    (void)::write(fd,line.data(),line.size()); ::close(fd);
}
#else
inline Selection load(const std::string&) { return {}; }
inline void writeLine(const std::string&) {}
#endif
struct Counts {
    U64 packets=0,tei=0,ccErrors=0,sameCc=0,disc=0,malformed=0,scrambled=0;
    U64 pusi=0,clearPes=0,badPrefix=0,shortHeader=0,pusiGapMax=0,pusiOver200=0;
    U64 pts=0,dts=0,ptsBack=0,dtsBack=0,ptsMax=0,dtsMax=0,pcr=0,pcrBack=0,pcrMax=0;
};
struct Track {
    Counts c{};
    int lastCc=-1;
    U64 lastPusi=0,lastPts=0,lastDts=0,lastPcr=0;
    bool ptsValid=false,dtsValid=false,pcrValid=false;
    static bool timestamp(const std::uint8_t* p,U64& v,unsigned prefix) {
        if((p[0]>>4U)!=prefix || !(p[0]&1U) || !(p[2]&1U) || !(p[4]&1U)) return false;
        v=((U64(p[0]>>1U)&7U)<<30U)|(U64(p[1])<<22U)|
          ((U64(p[2]>>1U)&127U)<<15U)|(U64(p[3])<<7U)|(p[4]>>1U);
        return true;
    }
    static void clock(U64 v,U64& last,bool& valid,U64& back,U64& maximum) {
        if(valid) {
            const U64 diff=(v-last)&((1ULL<<33U)-1U);
            if(diff>(1ULL<<32U)) ++back;
            else maximum=std::max(maximum,diff/90U);
        }
        last=v; valid=true;
    }
    void inspect(const std::uint8_t* p,U64 now,bool media) {
        ++c.packets;
        if(p[1]&0x80U) { ++c.tei; lastCc=-1; return; }
        const unsigned afc=(p[3]>>4U)&3U,cc=p[3]&15U;
        if(!afc) { ++c.malformed; lastCc=-1; return; }
        const bool payload=(afc&1U)!=0,adapt=(afc&2U)!=0;
        std::size_t start=4;
        if(adapt) {
            if(p[4]>183U || (payload && p[4]>182U)) { ++c.malformed; lastCc=-1; return; }
            start=5U+p[4];
            if(p[4] && (p[5]&0x80U)) {
                ++c.disc; lastCc=-1; lastPusi=0; ptsValid=dtsValid=pcrValid=false;
            }
            if(p[4]>=7U && (p[5]&0x10U)) {
                const U64 base=(U64(p[6])<<25U)|(U64(p[7])<<17U)|
                    (U64(p[8])<<9U)|(U64(p[9])<<1U)|(p[10]>>7U);
                ++c.pcr; clock(base,lastPcr,pcrValid,c.pcrBack,c.pcrMax);
            }
        }
        if(lastCc>=0) {
            if(payload && cc==static_cast<unsigned>(lastCc)) ++c.sameCc;
            else if(cc!=static_cast<unsigned>((lastCc+(payload?1:0))&15)) ++c.ccErrors;
        }
        lastCc=static_cast<int>(cc);
        if(p[3]&0xc0U) ++c.scrambled;
        if(!payload || !(p[1]&0x40U)) return;
        ++c.pusi;
        if(lastPusi && now>=lastPusi) {
            const auto gap=now-lastPusi;
            c.pusiGapMax=std::max(c.pusiGapMax,gap); c.pusiOver200+=gap>200;
        }
        lastPusi=now;
        if(!media || (p[3]&0xc0U)) return;
        if(start+3>188U) { ++c.shortHeader; return; }
        if(p[start] || p[start+1] || p[start+2]!=1) { ++c.badPrefix; return; }
        ++c.clearPes;
        if(start+9>188U) { ++c.shortHeader; return; }
        const unsigned flags=(p[start+7]>>6U)&3U;
        U64 value=0;
        if(flags>=2U && p[start+8]>=5U && start+14<=188U && timestamp(p+start+9,value,flags)) {
            ++c.pts; clock(value,lastPts,ptsValid,c.ptsBack,c.ptsMax);
        }
        if(flags==3U && p[start+8]>=10U && start+19<=188U && timestamp(p+start+14,value,1U)) {
            ++c.dts; clock(value,lastDts,dtsValid,c.dtsBack,c.dtsMax);
        }
    }
};
// Each probe belongs to one worker (or a serialized CA session).
class Probe {
public:
    Probe()=default;
    Probe(std::string id,const char* stage):id_(std::move(id)),stage_(stage) {}
    void configure(const std::string& id,const char* stage) {
        if(id_!=id || stage_!=stage) *this=Probe(id,stage);
    }
    void transport(const std::uint8_t* data,std::size_t bytes) noexcept {
        try {
            const auto now=nowMs();
            if(!active(now)) return;
            ++calls_; bytes_+=bytes;
            if(lastCall_) gapMax_=std::max(gapMax_,now-lastCall_);
            lastCall_=now;
            if(!data || bytes%188U) ++unaligned_;
            if(!data) return;
            for(std::size_t i=0;i+188U<=bytes;i+=188U) {
                const auto* p=data+i;
                if(p[0]!=0x47U) { ++badSync_; continue; }
                const int pid=((p[1]&31U)<<8U)|p[2];
                const int index=pid==sel_.video?0:pid==sel_.audio?1:pid==sel_.pcr?2:-1;
                if(index>=0) tracks_[static_cast<std::size_t>(index)].inspect(p,now,index!=2);
            }
        } catch(...) {}
    }
    void queue(U64 depth,U64 dropped,U64 waitUs,U64 callbackUs) noexcept {
        try {
            if(!active(nowMs())) return;
            ++queueCalls_; queuePeak_=std::max(queuePeak_,depth);
            if(dropValid_ && dropped>=lastDrop_) drops_+=dropped-lastDrop_;
            lastDrop_=dropped; dropValid_=true;
            waitMax_=std::max(waitMax_,waitUs); runMax_=std::max(runMax_,callbackUs);
        } catch(...) {}
    }
    void ca(U64 waitUs,U64 runUs,bool failed,bool retry) noexcept {
        try {
            if(!active(nowMs())) return;
            ++caCalls_; waitMax_=std::max(waitMax_,waitUs); runMax_=std::max(runMax_,runUs);
            slowWaits_+=waitUs>25000U; slowRuns_+=runUs>25000U;
            failures_+=failed; retries_+=retry;
        } catch(...) {}
    }
private:
    bool active(U64 now) {
        if(now>=nextPoll_) {
            nextPoll_=now+1000;
            const auto next=load(id_);
            if(!(next==sel_)) {
                if(sel_.enabled()) report(now);
                sel_=next; tracks_={}; lastCall_=0; dropValid_=false;
                clear(); window_=now/5000U*5000U;
            }
        }
        if(!sel_.enabled()) return false;
        const auto window=now/5000U*5000U;
        if(window!=window_) { report(now); clear(); window_=window; }
        return true;
    }
    void clear() {
        for(auto& t:tracks_) t.c={};
        calls_=bytes_=gapMax_=unaligned_=badSync_=0;
        queueCalls_=queuePeak_=drops_=waitMax_=runMax_=0;
        caCalls_=slowWaits_=slowRuns_=failures_=retries_=0;
    }
    void report(U64 now) {
        if(!(calls_||queueCalls_||caCalls_)) return;
        std::ostringstream o;
        o<<"INPUT_DIAG_V644 stream="<<id_<<" stage="<<stage_
         <<" window_ms="<<window_<<" report_ms="<<now
         <<" calls="<<calls_<<" bytes="<<bytes_<<" gap_max_ms="<<gapMax_
         <<" unaligned="<<unaligned_<<" bad_sync="<<badSync_
         <<" queue_calls="<<queueCalls_<<" queue_peak_bytes="<<queuePeak_
         <<" dropped_chunks_delta="<<drops_<<" wait_max_us="<<waitMax_
         <<" run_max_us="<<runMax_<<" ca_calls="<<caCalls_
         <<" slow_waits="<<slowWaits_<<" slow_runs="<<slowRuns_
         <<" failures="<<failures_<<" retries="<<retries_;
        const std::array<int,3> pids{sel_.video,sel_.audio,sel_.pcr};
        for(std::size_t i=0;i<3;++i) {
            if(i==2 && (pids[i]==pids[0] || pids[i]==pids[1])) continue;
            const auto& c=tracks_[i].c;
            const char* k=i==0?"v":i==1?"a":"p";
            o<<" "<<k<<"_pid="<<pids[i];
#define V644_FIELD(name,field) o<<" "<<k<<"_" name "="<<c.field
            V644_FIELD("packets",packets); V644_FIELD("tei",tei);
            V644_FIELD("cc_errors",ccErrors); V644_FIELD("same_cc",sameCc);
            V644_FIELD("disc",disc); V644_FIELD("malformed",malformed);
            V644_FIELD("scrambled",scrambled); V644_FIELD("pusi",pusi);
            V644_FIELD("clear_pes",clearPes); V644_FIELD("bad_prefix",badPrefix);
            V644_FIELD("short_header",shortHeader); V644_FIELD("pusi_gap_max_ms",pusiGapMax);
            V644_FIELD("pusi_over200",pusiOver200); V644_FIELD("pts",pts);
            V644_FIELD("dts",dts); V644_FIELD("pts_back",ptsBack);
            V644_FIELD("dts_back",dtsBack); V644_FIELD("pts_forward_max_ms",ptsMax);
            V644_FIELD("dts_forward_max_ms",dtsMax); V644_FIELD("pcr",pcr);
            V644_FIELD("pcr_back",pcrBack); V644_FIELD("pcr_forward_max_ms",pcrMax);
#undef V644_FIELD
        }
        o<<'\n'; writeLine(o.str());
    }
    std::string id_,stage_;
    Selection sel_{};
    std::array<Track,3> tracks_{};
    U64 nextPoll_=0,window_=0,lastCall_=0,lastDrop_=0;
    bool dropValid_=false;
    U64 calls_=0,bytes_=0,gapMax_=0,unaligned_=0,badSync_=0;
    U64 queueCalls_=0,queuePeak_=0,drops_=0,waitMax_=0,runMax_=0;
    U64 caCalls_=0,slowWaits_=0,slowRuns_=0,failures_=0,retries_=0;
};
} // namespace dvbstreamer5::inputdiag
