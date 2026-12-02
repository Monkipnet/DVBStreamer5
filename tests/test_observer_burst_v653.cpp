#include "media/SourcePcrPacketSchedule.h"
#include "media/ObserverPesDeadline.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace dvbstreamer5::media::mpegts;
static void require(bool ok, const char* why) { if (!ok) { std::cerr << why << '\n'; std::exit(1); } }
static long long simulate(bool ahead) {
    constexpr std::uint64_t rate = 4000000, hz = 27000000, wrap = (1ULL<<33)*300ULL;
    SourcePcrPacketSchedule schedule;
    std::vector<std::uint64_t> idx;
    std::uint64_t index=0;
    for (unsigned frame=0; frame<150; ++frame) {
        idx.push_back(index);
        schedule.observe(index,(wrap-hz/2+frame*hz/25)%wrap,false);
        index += frame%25==15 ? 900 : 50;
    }
    std::uint64_t sent=0, advancedCount=0, lastPcr=0;
    unsigned frame=0;
    long long maxLate=0, minLate=0;
    for (std::uint64_t slot=0;frame<125;++slot) {
        bool advanced=false;
        if (slot>0 && slot-lastPcr>=54) {lastPcr=slot; continue;}
        if (!schedule.due(sent,slot,rate,ahead && sent!=0,&advanced)) continue;
        advancedCount+=advanced;
        if (sent==idx[frame]) {
            const auto late=static_cast<long long>(slot*1504ULL*1000000ULL/rate)-frame*40000LL;
            maxLate=std::max(maxLate,late); minLate=std::min(minLate,late); ++frame; lastPcr=slot;
        }
        ++sent;
    }
    std::cout << (ahead?"prefetch":"legacy") << " max_late_us=" << maxLate << " min_late_us=" << minLate << " advanced=" << advancedCount << '\n';
    if(ahead) {require(advancedCount>0,"prefetch not exercised");require(minLate>=-200000,"too early");}
    return maxLate;
}
static ObserverPesDeadline::TsPacket pes(std::uint64_t dts, bool start, bool audio=false) {
    ObserverPesDeadline::TsPacket p{};
    p.fill(0xff); p[0]=0x47; p[1]=start?0x41:0x01; p[2]=audio?1:0; p[3]=0x10;
    if (!start) return p;
    p[4]=0; p[5]=0; p[6]=1; p[7]=audio?0xc0:0xe0;
    p[8]=0; p[9]=0; p[10]=0x80; p[11]=0x80; p[12]=5;
    p[13]=0x21|((dts>>29)&14); p[14]=dts>>22; p[15]=((dts>>14)&0xfe)|1;
    p[16]=dts>>7; p[17]=((dts<<1)&0xfe)|1;
    return p;
}
static void deadlineTest() {
    constexpr std::uint64_t wrap=(1ULL<<33)*300ULL;
    ObserverPesDeadline monitor;
    monitor.observe(pes(9000,true),wrap-2700000ULL); // DTS 100 ms, PCR -100 ms
    monitor.observe(pes(0,false),1350000ULL); // PCR 50 ms, 50 ms remain
    monitor.observe(pes(18000,true),4050000ULL); // complete previous PES at its LAST payload
    require(monitor.video().completed==1 && monitor.video().late==0,"first completed video PES");
    require(monitor.video().minStartUs==200000 && monitor.video().minEndUs==50000,"DTS wrap/end lead");
    monitor.observe(pes(0,false),6000000ULL);
    monitor.observe(pes(27000,true),6500000ULL);
    require(monitor.video().completed==2 && monitor.video().late==1 && monitor.video().maxTsBytes==376,"late video PES detected");
    monitor.observe(pes(36000,true,true),9000000ULL);
    monitor.observe(pes(0,false,true),9450000ULL);
    monitor.observe(pes(45000,true,true),10000000ULL);
    require(monitor.audio().completed==1 && monitor.audio().minEndUs==50000,"audio independently tracked");
    monitor.resetOpen();
    monitor.observe(pes(54000,true,true),12000000ULL);
    require(monitor.audio().completed==1,"reset cannot finalize abandoned epoch");
}
int main() {
    const auto old=simulate(false),now=simulate(true);
    require(old>250000 && now<250000 && now+100000<old,"burst phase not improved");
    deadlineTest();
    std::cout << "V653 burst scheduling and PES deadlines: OK\n";
}
