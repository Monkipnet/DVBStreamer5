#include "media/HardwareCiTransport.h"
#include <cstdlib>
#include <iostream>
using namespace dvbstreamer5::media::hardware_ci::transport;
static void check(bool ok,const char* what){if(!ok){std::cerr<<what<<'\n';std::exit(1);}}
int main(){
    Connection c(0,1);
    check(c.start(0).write==Bytes({0,1,0x82,1,1}),"create");
    check(c.receive({0,1,0x83,1,1,0x80,2,1,0x00},1).error.empty()&&c.state()==State::Active,"created + status");
    check(c.tick(100).write.empty(),"no early poll");
    check(c.tick(101).write==Bytes({0,1,0xa0,1,1}),"poll");
    check(c.receive({0,1,0x80,2,1,0x80},102).write==Bytes({0,1,0x81,1,1}),"receive request");
    auto r=c.receive({0,1,0xa1,3,1,0x11,0x22,0x80,2,1,0x80},103);
    check(!r.messageReady&&r.write==Bytes({0,1,0x81,1,1}),"fragment 1");
    r=c.receive({0,1,0xa0,2,1,0x33,0x80,2,1,0},104);
    check(r.messageReady&&r.message==Bytes({0x11,0x22,0x33}),"reassembled session PDU");
    Bytes payload(1500,0x45);
    r=c.send(payload,105);
    check(r.write.size()==1031&&r.write[2]==More,"outgoing fragmentation");
    r=c.receive({0,1,0x80,2,1,0},106);
    check(r.write[2]==Last&&r.write.size()==483,"outgoing last");
    check(c.receive({0,1,0x80,2,1,0},107).error.empty(),"outgoing ack");
    check(c.close(108).write==Bytes({0,1,0x84,1,1}),"close");
    check(c.receive({0,1,0x85,1,1},109).error.empty()&&c.state()==State::Idle,"deleted");
    c.start(200);check(!c.tick(5200).error.empty()&&c.state()==State::Failed,"timeout");
    c.reset();c.start(6000);
    check(!c.receive({1,1,0x83,1,1},6001).error.empty(),"foreign slot rejected");
    c.reset();c.start(7000);
    check(!c.receive({0,1,0x83,0x80,1},7001).error.empty(),"indefinite BER rejected");
    std::vector<Object> objects;
    check(!decode({0,1,0x83,1,2},0,1,objects),"foreign inner TC rejected");
    check(!decode({0,1,0xa0,5,1,2},0,1,objects),"truncated rejected");
    check(!decode({0,1,0x83,0x81,1,1},0,1,objects),"noncanonical length");
    auto packet=encode(3,4,Last,Bytes(128,0x55));
    check(decode(packet,3,4,objects)&&objects.size()==1&&objects[0].data.size()==128,"BER long length");
    c.reset();c.start(8000);c.receive({0,1,0x83,1,1},8001);c.tick(8101);
    check(!c.receive({0,1,0x80,2,1,0,0x80,1,1},8102).error.empty(),"malformed trailing status");
    c.reset();c.start(9000);
    check(!c.receive({0,1,0x83,1,1},14000).error.empty(),"late reply rejected");
    c.reset();c.start(15000);c.receive({0,1,0x83,1,1},15001);c.tick(15101);
    check(!c.receive({0,1,0x80,2,1,0,0x80,2,1,0},15102).error.empty(),"duplicate status rejected");
    std::cout<<"Hardware CI transport PASS\n";
}
