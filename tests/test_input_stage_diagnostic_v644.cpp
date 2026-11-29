#include "media/InputStageDiagnostic.h"
#include <array>
#include <cstdlib>
#include <iostream>
using namespace dvbstreamer5::inputdiag;
static void check(bool ok) { if(!ok) std::abort(); }
int main() {
    const auto s=select("other 100 101 100\nsat-1 2815 2816 2815\nsat-2 3071 3072 3071\n","sat-1");
    check(s.enabled() && s.video==2815 && s.audio==2816 && s.pcr==2815);
    check(select("sat-2 3071 3072 3071\n","sat-2").enabled());
    check(!select("sat-1 8191 2 3\n","sat-1").enabled());
    check(!select("sat-1 1 1 3\n","sat-1").enabled());
    check(!select("sat-1 1 2 3 extra\n","sat-1").enabled());
    check(!select("sat-1 1 2 3\n","sat-3").enabled());
    std::array<std::uint8_t,188> packet{};
    packet[0]=0x47; packet[1]=0x40; packet[3]=0x10;
    packet[6]=1; packet[7]=0xe0;
    const auto original=packet;
    Track pre,post;
    pre.inspect(packet.data(),1000,true);
    check(packet==original && pre.c.clearPes==1 && pre.c.badPrefix==0);
    packet[3]=0x13; post.inspect(packet.data(),1000,true);
    post.inspect(packet.data(),1250,true);
    check(post.c.sameCc==1 && post.c.pusiOver200==1);
    packet[3]=0x16; post.inspect(packet.data(),1300,true);
    check(post.c.ccErrors==1);
    packet[3]=0x97; packet[6]=9; post.inspect(packet.data(),1350,true);
    check(post.c.scrambled==1 && post.c.badPrefix==0);
    packet[3]=0x18; post.inspect(packet.data(),1400,true);
    check(post.c.badPrefix==1);
    packet[1]|=0x80; post.inspect(packet.data(),1450,true);
    check(post.c.tei==1);
    packet[1]&=0x7f; packet[3]=0x39; packet[4]=1; packet[5]=0x80;
    post.inspect(packet.data(),1500,true);
    check(post.c.disc==1 && post.c.ccErrors==1);
    U64 last=(1ULL<<33U)-90U,back=0,max=0; bool valid=true;
    Track::clock(90,last,valid,back,max); check(back==0 && max==2);
    Track::clock(0,last,valid,back,max); check(back==1);
    std::cout<<"V644 diagnostic parser and passive packet checks passed\n";
}
