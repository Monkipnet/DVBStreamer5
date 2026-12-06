#include "media/CopyCbrPcrNormalizer.h"
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace dvbstreamer5::media::mpegts;
using N=CopyCbrPcrNormalizer;
static constexpr std::uint64_t rate=4500000ULL;
static void req(bool x,const char* msg) { if (!x) { std::cerr<<msg<<'\n'; std::exit(1); } }
static Packet nullp() { Packet p{}; p.fill(0xff); p[0]=0x47;p[1]=0x1f;p[2]=0xff;p[3]=0x10;return p; }
static unsigned pid(const Packet& p) { return ((p[1]&31U)<<8U)|p[2]; }
static std::uint64_t read(const Packet& p) {
    const auto b=(std::uint64_t(p[6])<<25U)|(std::uint64_t(p[7])<<17U)|
        (std::uint64_t(p[8])<<9U)|(std::uint64_t(p[9])<<1U)|(p[10]>>7U);
    return b*300ULL+(((p[10]&1U)<<8U)|p[11]);
}
static void fixture(bool freeSlots,bool reset,bool mixed) {
    N n(rate,false); // isolated interpolation tests; production requires PSI proof
    std::vector<Packet> input,output;
    unsigned cc=0;
    const auto start=N::kWrap-300000ULL;
    for (unsigned s=0;s<700;++s) {
        Packet p=nullp();
        if (s%100==0) {
            const auto ticks=(start+std::uint64_t(s)*1504ULL*N::kHz/rate)%N::kWrap;
            CbrOutputPcrSmoothingPolicy::makeClockOnly(p,mixed&&s==100?259:258,cc,ticks);
            p[3]=0x30|(cc++&15U);p[4]=7;
            if(reset&&s==100) p[5]|=0x80;
        } else if (!freeSlots || s%5!=0) {
            p.fill(0x55); p[0]=0x47;p[1]=1;p[2]=2;p[3]=0x10|(cc++&15U);
        }
        input.push_back(p);
    }
    // Feed enough ordinary NULL datagrams to release all source slots.
    for (std::size_t s=0;s<input.size()+n.delayDatagrams()*7ULL;s+=7) {
        CbrDatagram dg;
        for (unsigned j=0;j<7;++j) dg[j]=s+j<input.size()?input[s+j]:nullp();
        if(n.push(dg)) for(const auto& p:dg) output.push_back(p);
    }
    req(output.size()==input.size(),"fixed delay one-for-one");
    std::uint64_t prev=0, maxgap=0; bool have=false; unsigned additions=0,lastCc=0;
    for(std::size_t i=0;i<input.size();++i) {
        const auto& a=input[i];const auto& b=output[i];
        if(pid(a)!=8191) req(a==b,"original packet or PES changed");
        if(pid(b)==258 && (b[3]&0x10U)) lastCc=b[3]&15U;
        if(pid(a)==8191 && pid(b)!=8191) {
            ++additions;
            req(pid(b)==258 && (b[3]&0x30U)==0x20U && (b[3]&15U)==lastCc,"inserted CC/PID");
            req(!(reset&&i<100),"insertion across discontinuity");
            req(!mixed,"inserted in mixed fixture");
        }
        if(pid(b)==258 && (b[3]&0x20U) && (b[5]&0x10U)) {
            const auto t=read(b);
            if(have && !(b[5]&0x80U)) maxgap=std::max(maxgap,(t+N::kWrap-prev)%N::kWrap);
            prev=t;have=true;
        }
    }
    req(additions==n.inserted(),"counter");
    if(freeSlots&&!reset&&!mixed) {
        req(additions==6,"one midpoint per complete 33ms bracket");
        req(maxgap<=N::kHz*20ULL/1000ULL,"PCR period <=20ms fixture");
    }
    if(!freeSlots||mixed) req(additions==0,"no eligible NULL or mixed PID");
    if(reset) req(additions==5,"resume after explicit discontinuity");
    if(mixed) req(n.mixedPid(),"mixed PID guard");
}
static Packet psi(std::uint16_t id,std::vector<std::uint8_t> s,bool bad=false){
    auto p=nullp();p[1]=0x40|((id>>8)&31U);p[2]=id&255U;p[3]=0x10;p[4]=0;
    auto c=CopyCbrProgramProof::crc(s.data(),s.size());
    if(bad)c^=1U;
    for(int i=3;i>=0;--i)s.push_back(static_cast<std::uint8_t>(c>>(8*i)));
    std::copy(s.begin(),s.end(),p.begin()+5);return p;
}
static Packet pat(bool multi=false,bool bad=false){
    std::vector<std::uint8_t> s={0,0xb0,static_cast<std::uint8_t>(multi?17:13),0,1,0xc1,0,0,0,1,0xe1,0};
    if(multi)s.insert(s.end(),{0,2,0xe1,1});
    return psi(0,s,bad);
}
static Packet pmt(){
    return psi(256,{2,0xb0,18,0,1,0xc1,0,0,0xe1,2,0xf0,0,0x1b,0xe1,2,0xf0,0});
}
static void defaultFixture(bool multi,bool bad,bool hd){
    N n(rate);unsigned cc=0;
    const unsigned step=hd?50U:100U;
    for(unsigned s=0;s<1050;s+=7){
        CbrDatagram dg;
        for(unsigned j=0;j<7;++j){
            const auto i=s+j;
            auto p=nullp();
            if(i==0)p=pat(multi,bad);
            else if(i==1)p=pmt();
            else if(i>=10&&(i-10)%step==0){
                CbrOutputPcrSmoothingPolicy::makeClockOnly(p,258,cc,std::uint64_t(i)*1504ULL*N::kHz/rate);
                p[3]=0x30|(cc++&15U);p[4]=7;
            }else if(i%5!=0){p[0]=0x47;p[1]=1;p[2]=2;p[3]=0x10|(cc++&15U);}
            dg[j]=p;
        }
        n.push(dg);
    }
    req(n.programConfirmed()==(!multi&&!bad),"PAT/PMT confirmation");
    if(multi||bad||hd)req(n.inserted()==0,"no unproven or short-bracket insertions");
    else req(n.inserted()==10 && n.skipped()==0,"default SD interpolation");
}
static void precisionFixture(bool fail,bool bad,bool wrap,bool timeline=true,bool unstable=false) {
    CopyCbrPrecisionClock clock(rate);
    const auto start=wrap?N::kWrap-100000ULL:10000000ULL;
    unsigned cc=0,signals=0;
    bool engaged=false;
    std::uint64_t lastTicks=0,lastSlot=0;
    for(unsigned slot=0;slot<210000;++slot){
        auto p=nullp();
        const bool anchor=slot>=2&&(slot-2)%50==0;
        const auto nominal=std::uint64_t(slot)*1504ULL*N::kHz/rate;
        const auto ideal=(start+nominal)%N::kWrap;
        if(slot%300==0)p=pat(false,bad);
        else if(slot%300==1)p=pmt();
        else if(anchor){
            const auto offset=unstable?nominal/2000ULL:
                (fail&&nominal>65ULL*N::kHz?400000ULL:((slot/50)%2?54000ULL:0ULL));
            CbrOutputPcrSmoothingPolicy::makeClockOnly(p,258,cc,(ideal+offset)%N::kWrap);
            p[3]=0x30|(cc++&15U);p[4]=7;
        }
        const auto original=p;
        clock.process(p,slot,timeline);
        if(!anchor||bad||!timeline||unstable||nominal<60ULL*N::kHz)
            req(p==original,"precision changed unqualified packet");
        if(anchor&&clock.active()){
            for(unsigned k=0;k<188;++k)if(k<5||k>=12)req(p[k]==original[k],"non-PCR bytes");
            if(engaged){
                const auto actual=(read(p)+N::kWrap-lastTicks)%N::kWrap;
                const auto wanted=std::uint64_t(slot-lastSlot)*1504ULL*N::kHz/rate;
                req(actual>=wanted&&actual<=wanted+1,"absolute slot clock");
            }else req(p==original,"engagement must be phase continuous");
            engaged=true;lastTicks=read(p);lastSlot=slot;
        }
        if(anchor&&clock.guarded()){
            req(read(p)==read(original),"fallback source clock");
            if(p[5]&0x80U)++signals;
        }
    }
    const bool qualified=!bad&&timeline&&!unstable;
    req(engaged==qualified,"qualification");
    req(clock.guarded()==(fail&&qualified),"precision guard");
    req(signals==(fail&&qualified?1U:0U),"fallback discontinuity");
    req(qualified?clock.rewritten()>0:clock.rewritten()==0,"rewrite counter");
    if(unstable)req(clock.warmupResets()>0,"unstable window must reset");
}
// Two real source gaps after qualification, with fresh PSI and a blocked
// reservoir interval on return. Assert no writes during every recovery warmup.
static void precisionRecoveryFixture(bool blocked) {
    CopyCbrPrecisionClock clock(rate);
    unsigned cc=0,signals=0;
    std::uint64_t lastRewrite=0;
    const std::uint64_t slotsPerSecond=rate/1504ULL;
    for(std::uint64_t slot=0;slot<205ULL*slotsPerSecond;++slot){
        const auto ns=slot*1504ULL*1000ULL/rate; // nominal milliseconds
        const bool gap=(ns>=65000&&ns<67000)||(ns>=132000&&ns<134000);
        const bool ready=!(ns>=65000&&ns<69000)&&!(ns>=132000&&ns<136000)&&
            (!blocked||ns<65000);
        const bool anchor=!gap&&slot>=2&&(slot-2)%50==0;
        auto p=nullp();
        if(!gap&&slot%300==0)p=pat();
        else if(!gap&&slot%300==1)p=pmt();
        else if(anchor){
            const auto t=(10000000ULL+slot*1504ULL*N::kHz/rate+((slot/50)%2?54000ULL:0ULL))%N::kWrap;
            CbrOutputPcrSmoothingPolicy::makeClockOnly(p,258,cc,t);
            p[3]=0x30|(cc++&15U);p[4]=7;
        }
        const auto original=p;
        clock.process(p,slot,true,ready);
        if(anchor&&(p[5]&0x80U)&&!(original[5]&0x80U))++signals;
        if(!clock.active()){
            req(clock.rewritten()==lastRewrite,"rewrite while recovering");
            if(anchor)req(read(p)==read(original),"recovery changed PCR");
        }
        if(ns>=69000&&ns<129000)req(!clock.active(),"early rearm");
        if(ns>=136000&&ns<196000)req(!clock.active(),"early second rearm");
        lastRewrite=clock.rewritten();
    }
    req(clock.recoveries()==(blocked?0U:2U),"automatic recovery count");
    req(clock.guardTrips()==(blocked?1U:2U),"recovery guard count");
    req(signals==(blocked?1U:2U),"one fallback signal per epoch");
    req(clock.active()!=blocked,"recovered active state");
    req(clock.rewritten()>0,"initial rewrite");
}
int main() {
    precisionRecoveryFixture(false);
    precisionRecoveryFixture(true);
    using C=CopyCbrPrecisionClock;
    req(C::enabled("new-copy",nullptr),"V667 default precision");
    req(!C::enabled("",nullptr),"empty stream id");
    req(!C::enabled("new-copy",""),"explicit precision off");
    req(C::enabled("sd","hd,sd")&&!C::enabled("new-copy","hd,sd"),"precision allowlist");
    req(!C::enabled("d","hd,sd"),"exact selector match");
    precisionFixture(false,false,false);
    precisionFixture(false,false,true);
    precisionFixture(true,false,false);
    precisionFixture(false,true,false);
    precisionFixture(false,false,false,false);
    precisionFixture(false,false,false,true,true);
    using P=CopyCbrProgramProof;
    req(P::enabled("new-tile",nullptr),"default on");
    req(!P::enabled("new-tile",""),"explicit off");
    req(P::enabled("sd","hd,sd")&&!P::enabled("new","hd,sd"),"legacy allowlist");
    defaultFixture(false,false,false);
    defaultFixture(false,false,true);
    defaultFixture(true,false,false);
    defaultFixture(false,true,false);
    fixture(true,false,false);fixture(false,false,false);
    fixture(true,true,false);fixture(true,false,true);
    std::cout<<"V665 copy CBR PCR: fixed delay, wrap, original packets, CC, NULL and discontinuity: PASS\n";
}
