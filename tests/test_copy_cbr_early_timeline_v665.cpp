#include "media/CbrTsPacer.h"
#include "media/CopyCbrPcrNormalizer.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <iostream>
using namespace dvbstreamer5::media::mpegts;
using Clock=std::chrono::steady_clock;
static constexpr std::uint64_t hz=27000000ULL,wrap=(1ULL<<33U)*300ULL;
static void req(bool ok,const char* why){if(!ok){std::cerr<<why<<'\n';std::exit(1);}}
static Packet media(std::uint64_t ticks,unsigned cc,bool pcr,bool reset=false){
    Packet p; p.fill(0x55);
    if(pcr){
        CbrOutputPcrSmoothingPolicy::makeClockOnly(p,258,cc,ticks);
        p[3]=0x30|(cc&15U); p[4]=7; if(reset)p[5]|=0x80;
        p[12]=0;p[13]=0;p[14]=1;p[15]=0xe0;
        p[18]=0x80;p[19]=0x80;p[20]=5;
        const auto pts=(ticks/300+45000ULL)% (1ULL<<33);
        p[21]=0x21|((pts>>29)&14);p[22]=pts>>22;p[23]=((pts>>14)&0xfe)|1;
        p[24]=pts>>7;p[25]=((pts<<1)&0xfe)|1;
    }else{p[0]=0x47;p[1]=1;p[2]=2;p[3]=0x10|(cc&15);}
    return p;
}
static std::uint64_t read(const Packet& p){
    const auto b=(std::uint64_t(p[6])<<25U)|(std::uint64_t(p[7])<<17U)|
        (std::uint64_t(p[8])<<9U)|(std::uint64_t(p[9])<<1U)|(p[10]>>7U);
    return b*300ULL+(((p[10]&1U)<<8U)|p[11]);
}
static void simulate(std::uint64_t rate,std::uint64_t useful,std::uint64_t period,bool outage){
    CbrTsPacer p(rate+799ULL,false,false,true,false,true,false,true,true);
    const auto t0=Clock::time_point(std::chrono::seconds(1));
    std::deque<Packet> expected;
    std::uint64_t logical=0,nextPcr=0,lastArrival=0,slot=0,firstSlot=0,firstTicks=0;
    unsigned cc=0,received=0,sent=0,pcrCount=0;
    bool have=false,started=false,resetDone=false;
    long double maxPhase=0;
    for(std::uint64_t dg=0;;++dg){
        const auto wall=dg*10528ULL*1000000000ULL/rate;
        if(wall>30000000000ULL)break;
        while(true){
            // Variable input payload bitrate, 40ms grouped arrivals and
            // occasional additional 60ms of network delay, FIFO preserved.
            const auto arrival=std::max<std::uint64_t>(lastArrival,((logical/40000000ULL)+1)*40000000ULL+
                ((logical/40000000ULL)%7==0?60000000ULL:0ULL));
            if(arrival>wall)break;
            const bool hasPcr=logical>=nextPcr;
            const bool reset=outage&&!resetDone&&logical>=13000000000ULL&&hasPcr;
            if(reset)resetDone=true;
            const auto ticks=(wrap-hz+logical*hz/1000000000ULL)%wrap;
            const auto packet=media(ticks,cc++,hasPcr,reset);
            req(p.enqueueAt(packet,t0+std::chrono::nanoseconds(arrival)),"enqueue");
            expected.push_back(packet);++received;
            lastArrival=arrival;
            if(hasPcr)nextPcr=logical+period;
            const auto instantRate=(logical/1000000000ULL)%2?useful:useful*8/10;
            logical+=1504ULL*1000000000ULL/instantRate;
            if(outage&&!resetDone&&logical>12000000000ULL&&logical<13000000000ULL)
                logical=13000000000ULL;
        }
        if(wall<350000000ULL)continue; // first arrival 100ms + 250ms reservoir
        CbrDatagram out;
        req(p.emitDatagram(t0+std::chrono::nanoseconds(wall),out),"emit");
        if(!started){
            req(p.copyEarlyTimeline()&&p.observerTimelineActive(),"early timeline not active at first output");
            started=true;
        }
        for(const auto& packet:out){
            const auto n=slot++;
            if(((packet[1]&31U)<<8U|packet[2])==8191)continue;
            req(!expected.empty()&&packet==expected.front(),"copy changed/lost/reordered TS");
            expected.pop_front();++sent;
            if(!(packet[3]&0x20U))continue;
            const auto ticks=read(packet);
            if(!have){have=true;firstSlot=n;firstTicks=ticks;}
            if(!outage){
                const long double nominal=(n-firstSlot)*1504.0L*hz/rate;
                const auto elapsed=(ticks+wrap-firstTicks)%wrap;
                const auto err=nominal>elapsed?nominal-elapsed:elapsed-nominal;
                maxPhase=std::max(maxPhase,err*1000/hz);
            }
            ++pcrCount;
        }
        req(p.queuedBytes()<1000000ULL,"unbounded reservoir");
    }
    req(received==sent+expected.size()&&sent>40000&&pcrCount>500,"fixture coverage");
    if(!outage)req(maxPhase<2.0L,"cold-start phase excursion >2ms");
    std::cout<<"copy rate "<<rate<<" outage="<<outage<<" phase_ms="<<static_cast<double>(maxPhase)<<"\n";
}
int main(){
    simulate(6500000ULL,5300000ULL,16666667ULL,false);
    simulate(4500000ULL,3350000ULL,33333333ULL,false);
    simulate(6500000ULL,5300000ULL,16666667ULL,true);
    const auto t=Clock::time_point(std::chrono::seconds(1));
    CbrTsPacer old(4500799ULL,false,false,true),early(4500799ULL,false,false,true,false,false,false,true,true);
    for(unsigned i=0;i<400;++i){auto p=media(0,i,false);req(old.enqueueAt(p,t)&&early.enqueueAt(p,t),"no PCR");}
    for(unsigned i=0;i<150;++i){CbrDatagram a,b;req(old.emitDatagram(t,a)&&early.emitDatagram(t,b)&&a==b,"no PCR fallback");}
    req(!early.observerTimelineActive(),"unproven source timeline");
    SourcePcrPacketSchedule broken;
    broken.observe(0,0,false);broken.observe(100,hz/25,false);
    broken.observe(200,2*hz/25,true);broken.observe(300,3*hz/25,false);
    req(!broken.hasContinuousLookahead(0,80ULL*27000ULL),"crossed reset at startup");
    std::cout<<"V665 copy early PCR timeline: PASS\n";
}
