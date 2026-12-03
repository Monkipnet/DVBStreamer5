#include "media/ObserverPesDeadline.h"
#include "media/ObserverAudioPriority.h"
#include <cstdlib>
#include <iostream>
using namespace dvbstreamer5::media::mpegts;
static void require(bool ok, const char* why) {
    if (!ok) { std::cerr << why << '\n'; std::exit(1); }
}
static ObserverPesDeadline::TsPacket pes(std::uint16_t pid, std::uint8_t id,
                                           std::uint64_t pts) {
    ObserverPesDeadline::TsPacket p{};
    p[0]=0x47; p[1]=0x40U|(pid>>8); p[2]=pid&255U; p[3]=0x10;
    auto* q=p.data()+4;
    q[2]=1; q[3]=id; q[6]=0x80; q[7]=0x80; q[8]=5;
    q[9]=0x21U|((pts>>29)&14U); q[10]=(pts>>22)&255U;
    q[11]=1U|((pts>>14)&254U); q[12]=(pts>>7)&255U;
    q[13]=1U|((pts<<1)&254U);
    return p;
}
int main() {
    constexpr std::uint64_t t=27000000, rate=4000000;
    ObserverPesDeadline d;
    d.observe(pes(259,0xc0,90000+8890),t);
    d.observe(pes(259,0xc0,90000+2160+16650),t+648000);
    require(d.audio().minEndUs==98777 && !d.recentAudioSafe(t+648000,100000),"low completed PES");
    d.observe(pes(259,0xc0,90000+4320+16650),t+1296000);
    require(d.recentAudioSafe(t+1296000,100000),"fresh PES recovers");
    require(d.audio().minEndUs==98777 && d.audio().completed==2,"lifetime statistics retained");
    d.observe(pes(258,0xe0,90000+45000),t);
    require(d.openVideoFits(t,100,rate),"open video fits");
    require(!d.openVideoFits(t,2000,rate),"oversized open video blocked");
    d.resetOpen();
    require(!d.recentAudioSafe(t+1296000,100000) && !d.openVideoFits(t,100,rate),"reset invalidates current checks");
    ObserverAudioPriority a;
    auto p=pes(259,0xc0,90000+18000);
    a.enqueue(p,10); p[1]&=~0x40U; a.enqueue(p,11);
    a.retireBefore(11);
    require(!a.reserveFits(11,t,rate),"incomplete queued audio blocked");
    a.enqueue(pes(259,0xc0,90000+20160),20);
    require(a.reserveFits(11,t,rate),"complete queued audio fits");
    require(!a.reserveFits(11,t+5000000,rate),"urgent queued audio blocked");
    std::cout << "V660 PES reserve integration: OK\n";
}
