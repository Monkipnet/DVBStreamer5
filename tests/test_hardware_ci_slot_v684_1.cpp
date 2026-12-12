#include "media/HardwareCiLinuxLink.h"
#include <cstdlib>
#include <iostream>
using namespace dvbstreamer5::media::hardware_ci;
static void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    check(ciSlotFailure(true,true,false,false)==CiLinkFailure::SlotMissing,"physical removal");
    check(ciSlotFailure(true,true,true,false)==CiLinkFailure::SlotNotReady,"insertion not ready");
    check(ciSlotFailure(true,true,true,true)==CiLinkFailure::None,"module ready");
    check(ciSlotFailure(false,true,true,true)==CiLinkFailure::DeviceIo,"ioctl failure");
    check(ciSlotFailure(true,false,true,true)==CiLinkFailure::Unsupported,"non link slot");
    SlotInbox box;
    using R=SlotInbox::Route;
    check(box.reserve(0)&&box.reserve(1)&&!box.reserve(0)&&!box.reserve(32),"slot reservations");
    transport::Connection a(0),b(1);
    auto x=a.start(0),y=b.start(0);
    check(x.write[0]==0&&y.write[0]==1,"independent transport creation");
    Bytes ra{0,1,0x83,1,1},rb{1,1,0x83,1,1};
    check(box.route(rb,2)==R::Queued&&box.route(ra,2)==R::Queued,"out of order physical replies");
    check(a.receive(box.take(0),1).error.empty()&&b.receive(box.take(1),1).error.empty(),"slot dispatch");
    check(a.state()==transport::State::Active&&b.state()==transport::State::Active,"both transports active");
    check(a.close(2).write[0]==0,"close slot zero");
    check(box.route({0,1,0x85,1,1},2)==R::Queued,"delete reply");
    check(a.receive(box.take(0),3).error.empty()&&a.state()==transport::State::Idle,"slot zero closed");
    box.release(0,true);
    check(b.state()==transport::State::Active&&!box.failed(1),"slot one unaffected");
    check(box.route(ra,2)==R::Inactive,"inactive slot ignored");
    check(box.reserve(0),"clean reopen");
    for(unsigned i=0;i<16;++i)check(box.route(ra,2)==R::Queued,"bounded queue");
    check(box.route(ra,2)==R::Overflow&&box.failed(0)&&!box.failed(1),"isolated overflow");
    check(box.route(rb,2)==R::Queued&&box.take(1)==rb,"other slot still receives");
    box.release(0,false);check(!box.reserve(0),"failed slot quarantined");
    check(box.route({2,1,0x83,1,1},2)==R::Invalid,"outside physical capability");
    check(box.route({1},2)==R::Invalid,"short device record");
    check(box.route({1,1,0x83},2)==R::Overflow&&box.failed(1),"malformed active slot frame");
    box.release(1,false);check(!box.reserve(1),"quarantine second slot");
    // A delayed record from the removed CAM cannot be dispatched on the old
    // device generation, even after a different slot has released cleanly.
    check(box.route(ra,2)==R::Inactive&&box.take(0).empty(),"quarantined slot drops delayed replies");
    check(!box.reserve(0),"no reuse of quarantined session");
    SlotInbox independent;check(independent.reserve(0),"different physical node unaffected");
    check(independent.route(ra,1)==R::Queued&&independent.take(0)==ra,"independent device remains active");
    SlotInbox fresh;check(fresh.reserve(0)&&fresh.reserve(1),"new device generation clears quarantine");
    check(fresh.take(0).empty()&&fresh.take(1).empty(),"no retained frames across device generations");
    LinuxCiLink link;std::string error;
    check(!link.open(-1,-1,error,32),"invalid slot rejected");
    std::cout<<"Hardware CI multi-slot PASS\n";
}
