#include "media/CbrTsPacer.h"
#include "media/VaapiHrdPolicy.h"
#include "media/ObserverDtsReserveWindow.h"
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

int main() {
    using C=ObserverPcrClock;
    using G=ObserverNativeDtsGuard;
    using W=ObserverDtsReserveWindow;
    using namespace dvbstreamer5::media::codec;
    req(C::selectedByDefault("new-tile",nullptr),"PCR and DTS default on");
    req(!C::selectedByDefault("new-tile",""),"explicit empty disables");
    req(C::selectedByDefault("sd","hd,sd")&&!C::selectedByDefault("other","hd,sd"),"legacy allowlist");
    req(!C::selectedByDefault("",nullptr),"no empty tile");
    req(mp3LowDelayEnabled("mp3",nullptr)&&!mp3LowDelayEnabled("mp3",""),"MP3 default and optout");
    req(mp3LowDelayEnabled("sd","sd")&&!mp3LowDelayEnabled("other","sd"),"legacy MP3 selector");
    req(vaapiStrictHrdEnabled("hd",nullptr,nullptr)&&!vaapiStrictHrdEnabled("hd","1",nullptr),"HRD default unchanged");
    req(G::fits(0,0,1100,rate,50000)&&!G::fits(0,0,1100,rate,100000),"stronger video margin");
    req(W::fits(0,hz/2,1100,rate,50000)&&!W::fits(0,hz/2,1100,rate,100000),"stronger queued proof");
    req(!W::fits(0,hz/2,0,rate,100000),"unknown deadline fails closed");
    CbrTsPacer pacer(4000777ULL,false,false,true,true,true,true);
    auto now=std::chrono::steady_clock::time_point(std::chrono::seconds(1));
    std::uint64_t tick=100*hz,input=0,output=0;
    unsigned vc=0,ac=0;
    for(unsigned f=0; f<100; ++f,tick+=hz/25) {
        const unsigned count=f%6==3?500U:12U;
        for(unsigned i=0;i<count;++i) {req(pacer.enqueueAt(video(tick,vc++,i==0),now),"video enqueue");++input;}
        req(pacer.enqueueAt(audio(tick,ac++),now),"audio enqueue");++input;
    }
    for(unsigned i=0;i<2500 && pacer.queuedPackets();++i) {
        CbrDatagram dg;req(pacer.emitDatagram(now,dg),"physical emission");
        now+=std::chrono::microseconds(2632);
        for(const auto& p:dg) {
            req(p[0]==0x47,"sync");
            const auto pid=((p[1]&31)<<8)|p[2];
            if(pid!=0x1fff && (p[3]&0x10)) ++output;
        }
    }
    req(input==output,"large bracket fixture no payload lost");
    std::cout<<"V664 default policies and stronger proof: OK, early PCR="<<pacer.observerEarlyPcrSlots()
             <<" fresh loans="<<pacer.observerFreshDeadlineLoans()<<"\n";
}
