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
static void precisionFixture(bool fail,bool bad,bool wrap) {
    CopyCbrPrecisionClock clock(rate);
    auto a=pat(false,bad),b=pmt();
    clock.process(a,0);clock.process(b,1);
    const auto start=wrap?N::kWrap-100000ULL:10000000ULL;
    unsigned cc=0;
    for(unsigned slot=2;slot<402;++slot){
        auto p=nullp();
        const bool anchor=(slot-2)%50==0;
        const auto ideal=(start+std::uint64_t(slot-2)*1504ULL*N::kHz/rate)%N::kWrap;
        if(anchor){
            const auto offset=slot==2?0ULL:(fail&&slot>=152?400000ULL:54000ULL);
            CbrOutputPcrSmoothingPolicy::makeClockOnly(p,258,cc,(ideal+offset)%N::kWrap);
            p[3]=0x30|(cc++&15U);p[4]=7;
        }
        const auto original=p;
        clock.process(p,slot);
        if(!anchor||bad) req(p==original,"precision must pass unrelated packets or unproven PSI");
        else{
            for(unsigned i=0;i<188;++i)if(i<5||i>=12)req(p[i]==original[i],"precision altered non-PCR bytes");
            if(!fail||slot<152)req(read(p)==ideal,"precision slot clock including wrap");
            else{
                req(read(p)==read(original),"guard must retain source clock");
                req(bool(p[5]&0x80U)==(slot==152),"one fallback discontinuity");
            }
        }
    }
    req(clock.guarded()==(fail&&!bad),"precision guard state");
    req(clock.fallbackSignals()==(fail&&!bad?1U:0U),"precision fallback counter");
    req(bad?clock.rewritten()==0:clock.rewritten()>0,"precision rewrite counter");
}
int main() {
    precisionFixture(false,false,false);
    precisionFixture(false,false,true);
    precisionFixture(true,false,false);
    precisionFixture(false,true,false);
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
