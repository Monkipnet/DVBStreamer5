#include "media/ObserverAudioPriority.h"
#include <cstdlib>
#include <iostream>
using dvbstreamer5::media::mpegts::ObserverAudioPriority;
using Packet=ObserverAudioPriority::Packet;
static void require(bool ok,const char* why){if(!ok){std::cerr<<why<<'\n';std::exit(1);}}
static Packet pes(std::uint64_t pts,unsigned pid=259){
    Packet p{};p.fill(0xff);p[0]=0x47;p[1]=0x40U|(pid>>8);p[2]=pid&255;p[3]=0x10;
    p[4]=0;p[5]=0;p[6]=1;p[7]=0xc0;p[8]=0;p[9]=0;p[10]=0x80;p[11]=0x80;p[12]=5;
    p[13]=0x21|((pts>>29)&14);p[14]=pts>>22;p[15]=((pts>>14)&0xfe)|1;p[16]=pts>>7;p[17]=((pts<<1)&0xfe)|1;
    return p;
}
int main(){
    constexpr auto none=ObserverAudioPriority::kNone; constexpr auto rate=4000000ULL;
    ObserverAudioPriority q;
    q.enqueue(pes(9000),1);q.enqueue(pes(18000),100);
    auto cont=pes(18000);cont[1]&=~0x40U;cont[3]=0x11;q.enqueue(cont,101);
    require(q.choose(0,4000000,rate)==none,"first PES barrier");
    require(q.choose(10,2000000,rate)==none,"too early");
    require(q.choose(10,3000000,rate)==100,"urgent audio start");q.emittedEarly(100);
    require(q.choose(10,3000000,rate)==101,"same PID order");q.emittedEarly(101);
    require(q.choose(10,3000000,rate)==none,"no duplicate");
    q.enqueue(pes(27000),200);auto reset=pes(0,258);reset[3]=0x30;reset[4]=7;reset[5]=0x80;q.enqueue(reset,1500);
    q.enqueue(pes(27000),1600);require(q.choose(20,7000000,rate)==none,"do not cross reset");
    require(q.choose(1501,7000000,rate)==1600,"new epoch after barrier");
    q.enqueue(pes(27000,260),1601);require(q.choose(1501,7000000,rate)==none,"multiple audio PID excluded");
    ObserverAudioPriority wrap;wrap.enqueue(pes(0),1);wrap.enqueue(pes(4500),80);
    require(wrap.choose(2,ObserverAudioPriority::kWrap-1000000,rate)==80,"wrap-aware deadline");
    ObserverAudioPriority unsafe;unsafe.enqueue(pes(0),1);auto invalid=pes(0);invalid[13]=0;unsafe.enqueue(invalid,50);unsafe.enqueue(pes(9000),51);
    require(unsafe.choose(2,2000000,rate)==none,"no overtaking invalid PES");
    std::cout<<"V654 audio priority: OK\n";
}
