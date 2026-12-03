#include "media/CbrTsPacer.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
using namespace dvbstreamer5::media::mpegts;
static constexpr std::uint64_t hz = 27000000ULL, rate = 4000000ULL;
static void req(bool ok, const char* why) { if (!ok) { std::cerr << why << '\n'; std::exit(1); } }
static void ts(Packet& p, unsigned at, std::uint64_t v) {
    p[at]=0x21|((v>>29)&14); p[at+1]=v>>22; p[at+2]=((v>>14)&0xfe)|1;
    p[at+3]=v>>7; p[at+4]=((v<<1)&0xfe)|1;
}
static Packet video(std::uint64_t ticks, unsigned cc, bool start) {
    Packet p{}; p[0]=0x47; p[1]=start?0x41:1; p[2]=2;
    p[3]=(start?0x30:0x10)|(cc&15);
    if (start) {
        auto b=ticks/300, e=ticks%300;
        p[4]=7; p[5]=0x10; p[6]=b>>25; p[7]=b>>17; p[8]=b>>9;
        p[9]=b>>1; p[10]=((b&1)<<7)|0x7e|(e>>8); p[11]=e;
        p[14]=1; p[15]=0xe0; p[18]=0x80; p[19]=0x80; p[20]=5;
        ts(p,21,(ticks/300+45000)&((1ULL<<33)-1));
    }
    return p;
}
static Packet audio(std::uint64_t ticks,unsigned cc) {
    Packet p{}; p[0]=0x47; p[1]=0x41; p[2]=1; p[3]=0x10|(cc&15);
    p[6]=1; p[7]=0xc0; p[10]=0x80; p[11]=0x80; p[12]=5;
    ts(p,13,(ticks/300+27000)&((1ULL<<33)-1)); return p;
}
static void simulation(unsigned pauseSeconds, bool repeat) {
    CbrTsPacer pacer(4000777ULL,false,false,true,true,true,true);
    auto now=std::chrono::steady_clock::time_point(std::chrono::seconds(1));
    std::uint64_t tick=100*hz, input=0, output=0;
    unsigned vc=0, ac=0;
    auto feed=[&](unsigned frames) {
        for(unsigned f=0; f<frames; ++f,tick+=hz/25) {
            for(unsigned i=0;i<65;++i) {
                req(pacer.enqueueAt(video(tick,vc++,i==0),now),"enqueue video"); ++input;
            }
            req(pacer.enqueueAt(audio(tick,ac++),now),"enqueue audio"); ++input;
        }
    };
    auto emit=[&]() {
        CbrDatagram dg; req(pacer.emitDatagram(now,dg),"physical CBR emission");
        now+=std::chrono::microseconds(2632);
        for(const auto& p:dg) {
            req(p[0]==0x47,"sync");
            const auto pid=((p[1]&31)<<8)|p[2];
            if(pid!=0x1fff && (p[3]&0x10)) ++output;
        }
    };
    auto drain=[&]() {
        for(unsigned i=0;i<4000 && pacer.queuedPackets();++i) emit();
        req(pacer.queuedPackets()==0,"bounded drain");
    };
    feed(40);
    for(unsigned i=0;i<120;++i) emit();
    req(pacer.observerPcrSmoothingActive(),"initial observer active");
    drain();
    for(unsigned cycle=0;cycle<(repeat?2U:1U);++cycle) {
        for(unsigned i=0;i<pauseSeconds*380+5;++i) emit();
        req(pacer.observerRecoveryPending(),"outage armed");
        const auto inserted=pacer.clockOnlyPcrPackets();
        feed(40);
        for(unsigned i=0;i<500;++i) emit();
        req(pacer.observerRecoveries()==cycle+1,"automatic native recovery");
        req(pacer.observerPcrSmoothingActive(),"smoothing restored");
        req(pacer.clockOnlyPcrPackets()>inserted,"synthetic PCR resumes");
        drain();
    }
    req(input==output,"no payload loss or duplication");
}
int main() {
    ObserverPcrClock c;
    c.observe(0,0,rate,false);
    req(c.suspendForOutage(),"outage permission");
    req(!c.recoverAfterOutage(hz,100,false),"unverified recovery rejected");
    req(c.recoverAfterOutage(hz,100,true),"verified recovery");
    req(c.active(),"clock active after recovery");
    req(c.observe(10*hz,101,rate,false).guard,"ordinary phase still guards");
    req(!c.suspendForOutage() && !c.recoverAfterOutage(10*hz,102,true),"ordinary guard still latched");
    for(unsigned seconds : {1U,5U,10U,30U,60U,300U}) simulation(seconds, seconds==30);
    std::cout << "V662 outage recovery: OK\n";
}
