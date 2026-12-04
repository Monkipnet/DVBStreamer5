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
    N n(rate);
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
int main() {
    fixture(true,false,false);fixture(false,false,false);
    fixture(true,true,false);fixture(true,false,true);
    std::cout<<"V665 copy CBR PCR: fixed delay, wrap, original packets, CC, NULL and discontinuity: PASS\n";
}
