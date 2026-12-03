#include "media/CbrTsPacer.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <deque>
#include <algorithm>
using namespace dvbstreamer5::media::mpegts;
static constexpr std::uint64_t hz = 27000000ULL;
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

// Drive packet arrival and datagram output on one virtual physical clock;
// only the initial healthy reservoir is prefilled. After the outage the
// producer returns at 25 fps, with repeatable 640 ms media-delivery stalls.
static void paced(std::uint64_t rate, bool timestampJump) {
    CbrTsPacer pacer(rate+777,false,false,true,true,true,true);
    auto now=std::chrono::steady_clock::time_point(std::chrono::seconds(1));
    const auto origin=now;
    std::uint64_t ticks=100*hz, slots=0, input=0, output=0;
    unsigned vc=0, ac=0, frame=0;
    std::deque<Packet> expectedVideo, expectedAudio;
    auto feed=[&](bool burst=false) {
        const unsigned count=burst?400U:65U;
        for(unsigned i=0;i<count;++i) {
            const auto p=video(ticks,vc++,i==0);
            req(pacer.enqueueAt(p,now),"video enqueue");
            expectedVideo.push_back(p); ++input;
        }
        const auto a=audio(ticks,ac++);
        req(pacer.enqueueAt(a,now),"audio enqueue");
        expectedAudio.push_back(a); ++input;
        ticks+=hz/25; ++frame;
    };
    auto emit=[&]() {
        CbrDatagram dg; req(pacer.emitDatagram(now,dg),"CBR");
        for(const auto& p:dg) {
            req(p[0]==0x47,"TS sync");
            const auto pid=((p[1]&31)<<8)|p[2];
            if(pid==0x1fff || !(p[3]&0x10)) continue;
            req(pid==257 || pid==258,"known payload PID");
            auto& q=pid==258?expectedVideo:expectedAudio;
            req(!q.empty(),"no duplicated payload");
            auto original=q.front(); q.pop_front();
            if(pid==258 && (original[3]&0x20)) {
                original[5]=p[5]; // explicit epoch flag is permitted
                for(unsigned k=6;k<=11;++k) original[k]=p[k];
            }
            req(original==p,"payload/PTS/DTS/CC unchanged per PID");
            ++output;
        }
        slots+=7;
        now=origin+std::chrono::microseconds(slots*1504000000ULL/rate);
    };
    auto advance=[&](std::uint64_t us) {
        const auto end=now+std::chrono::microseconds(us);
        while(now<end) emit();
    };
    auto realtime=[&](unsigned seconds,bool jitter) {
        const auto start=now, end=start+std::chrono::seconds(seconds);
        auto next=start;
        while(now<end) {
            const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(now-start).count();
            const auto cycle=elapsed%10000;
            const bool withheld=jitter && cycle>=4500 && cycle<5140;
            while(next<=now && !withheld) {
                feed(jitter && frame%250==180);
                next+=std::chrono::milliseconds(40);
            }
            emit();
        }
        // deliver pending frames before switching test phases
        while(next<end) { feed(); next+=std::chrono::milliseconds(40); }
    };
    for(unsigned i=0;i<75;++i) feed();
    realtime(8,false);
    req(pacer.observerPcrSmoothingActive(),"healthy before outage");
    const auto healthy=pacer.queuedBytes();
    req(healthy>500000,"healthy reference reservoir");
    advance(30000000);
    req(pacer.observerRecoveryPending() && pacer.observerOutages()==1,"drained outage armed");
    if(timestampJump) ticks+=30*hz;
    const auto inserted=pacer.clockOnlyPcrPackets();
    realtime(60,true);
    req(pacer.observerRecoveries()==1,"recovered with paced arrival");
    req(pacer.observerPcrSmoothingActive() && !pacer.observerPcrGuardTripped(),"post-outage jitter does not latch guard");
    req(pacer.observerReservoirReady()>=pacer.observerReservoirTarget(),"restored learned reservoir");
    req(pacer.observerReservoirReady()>=healthy*3/4,"restore at least 75 percent pre-outage bytes");
    req(pacer.observerReservoirTimeouts()==0 && pacer.observerReservoirRetries()==0,"no timeout or retry in sustainable fixture");
    req(pacer.clockOnlyPcrPackets()>inserted,"PCR generation resumed");
    req(pacer.observerDeadlineViolations()==0,"no actual DTS deadline violations");
    req(pacer.observerVideoDeadline().late==0 && pacer.observerAudioDeadline().late==0,"no late PES");
    // A second genuine outage must still work independently.
    advance(30000000);
    req(pacer.observerOutages()==2 && pacer.observerRecoveryPending(),"second outage armed");
    realtime(20,true);
    req(pacer.observerRecoveries()==2 && pacer.observerPcrSmoothingActive(),"second recovery stable");
    advance(8000000);
    req(expectedVideo.empty() && expectedAudio.empty() && input==output,"all original payload delivered");
    std::cout<<"V663 paced "<<rate<<" target="<<pacer.observerReservoirTarget()
             <<" ready="<<pacer.observerReservoirReady()<<" PASS\n";
}
int main() {
    paced(4000000,false);
    paced(5300000,true);
    using G=ObserverNativeDtsGuard;
    // 250 KiB is not a valid unconditional deadline promise at 4 Mbps.
    req(!G::fits(0,0,1362,4000000),"reject oversized 4M bracket");
    req(G::fits(0,0,1362,5300000),"250 KiB transport budget at 5.3M");
    ObserverPcrClock c; c.observe(0,0,4000000,false);
    req(c.observe(0,1500,4000000,false).guard,"phase guard");
    req(!c.allowReservoirRetry(false),"no arbitrary retry");
    req(c.allowReservoirRetry(true),"caller-proven starvation retry");
    req(!c.recoverAfterOutage(0,1501,false),"still needs DTS proof");
    req(c.recoverAfterOutage(0,1501,true),"verified retry");
    std::cout<<"V663 reservoir recovery: OK\n";
}
