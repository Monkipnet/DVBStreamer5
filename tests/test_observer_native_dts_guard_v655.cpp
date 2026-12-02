#include "media/ObserverNativeDtsGuard.h"
#include <cstdlib>
#include <iostream>
using G=dvbstreamer5::media::mpegts::ObserverNativeDtsGuard;
static void req(bool ok,const char* why){if(!ok){std::cerr<<why<<'\n';std::exit(1);}}
static G::Packet video(std::uint64_t dts){
    G::Packet p{};p[0]=0x47;p[1]=0x41;p[2]=2;p[3]=0x30;p[4]=7;p[5]=0x10;
    auto* q=p.data()+12;q[2]=1;q[3]=0xe0;q[6]=0x80;q[7]=0x80;q[8]=5;
    q[9]=0x21|((dts>>29)&14);q[10]=dts>>22;q[11]=((dts>>14)&0xfe)|1;q[12]=dts>>7;q[13]=((dts<<1)&0xfe)|1;
    return p;
}
int main(){
    constexpr std::uint64_t hz=G::kHz, wrap=G::kWrap, rate=5300000ULL;
    const auto src=wrap-hz/4, now=(src+hz*3/10)%wrap;
    auto p=video(22500);req(G::nativeVideo(p,src),"native DTS relation across wrap");
    p[5]|=0x80;req(!G::nativeVideo(p,src),"reject discontinuity");
    p=video(22501);req(!G::nativeVideo(p,src),"reject wrong DTS relation");
    req(G::fits(now,src,300,rate),"300ms phase but feasible short PES");
    req(!G::fits(now,src,1000,rate),"large PES cannot meet deadline");
    req(!G::fits(now,src,0,rate),"missing next boundary");
    req(!G::fits((src+hz/2)%wrap,src,1,rate),"expired deadline");
    req(G::fallbackTrusted(src,(src+hz/25)%wrap,(src+hz/50)%wrap,hz/50),"short coherent fallback");
    req(!G::fallbackTrusted(src,(src+hz/25)%wrap,(src+hz/5)%wrap,hz/5),"stale fallback");
    req(!G::fallbackTrusted(src,(src+wrap-hz/25)%wrap,src,0),"backward fallback");
    std::cout<<"V655 native DTS guard: OK\n";
}
