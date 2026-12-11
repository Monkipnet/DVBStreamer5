#include "media/HardwareCiLinuxLink.h"
#include <array>
#include <cstdlib>
#include <iostream>
using namespace dvbstreamer5::media::hardware_ci;
static void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
static Bytes pmt(){
    Bytes p{2,0xb0,0,0,42,0xc1,0,0,0xe1,0,0xf0,12,
        9,4,6,4,0xe1,0x23,9,4,1,0,0xe1,0x24,0x1b,0xe1,0,0xf0,0};
    p[2]=static_cast<std::uint8_t>(p.size()+1);auto c=mpegCrc(p.data(),p.size());
    for(int i=24;i>=0;i-=8)p.push_back(static_cast<std::uint8_t>(c>>i));return p;
}
int main(){
    session::CaPmtReply reply;
    check(session::parseCaPmtReply({0,42,0xc1,0x81,0xe1,0,0x81},reply)&&reply.program==42&&reply.streams.at(256)==0x81,"reply fields");
    check(!session::parseCaPmtReply({0,42,0xc1,0x81,0xe1},reply),"truncated reply");
    check(!session::parseCaPmtReply({0,42,0xc1,0x81,0xe1,0,0x81,0xe1,0,0x81},reply),"duplicate PID");
    Bytes encoded;std::string error;const std::vector<std::uint16_t> caids{0x0604},wrong{0x0500};
    check(caPmt(pmt(),3,1,encoded,error,&caids),"compatible CAID");
    check(encoded==Bytes({0x9f,0x80,0x32,18,3,0,42,0xc1,0xf0,7,1,9,4,6,4,0xe1,0x23,0x1b,0xe1,0,0xf0,0}),"filter descriptors");
    check(!caPmt(pmt(),3,1,encoded,error,&wrong),"incompatible CAID");
    ServiceController c(0,1,true);std::uint64_t now=0;
    auto take=[&](){auto b=c.pendingWrite();check(!b.empty(),"expected wire write");c.written();return b;};
    auto rx=[&](const Bytes& b){check(c.receive(b,++now),"receive record");};
    auto tick=[&](){check(c.tick(++now),"tick");};
    auto ack=[&](){rx({0,1,0x80,2,1,0});};
    auto push=[&](const Bytes& p){
        now+=100;tick();check(take()[2]==transport::Last,"poll");
        rx({0,1,0x80,2,1,0x80});check(take()[2]==transport::Receive,"receive");
        auto b=transport::encode(0,1,transport::Last,p);b.insert(b.end(),{0x80,2,1,0});rx(b);
    };
    auto drain=[&](unsigned count){
        for(unsigned i=0;i<count;++i){tick();check(take()[2]==transport::Last,"session output");ack();}
    };
    auto open=[&](std::uint32_t r){Bytes p{0x91,4};session::put32(p,r);push(p);drain(2);};
    check(c.start(now)&&take()[2]==transport::Create,"start");
    rx({0,1,0x83,1,1});
    check(!c.select(pmt(),error),"not ready");
    check(!c.mmiCommand(ServiceController::MmiAction::Enter,0,{},error),"MMI not ready");
    open(session::ResourceManager);
    push(session::apdu(1,session::Profile,{}));drain(1);
    push(session::apdu(1,session::ProfileEnquiry));drain(1);
    open(session::ApplicationInfo);
    push(session::apdu(2,session::ApplicationReply,{1,0,1,0,2,1,'X'}));
    open(session::ConditionalAccess);
    push(session::apdu(3,session::CaReply,{6,4}));
    check(c.ready()&&c.select(pmt(),error)&&c.program()==42,"select");
    check(!c.select(pmt(),error),"second program rejected");
    tick();auto wire=take();check(wire[2]==transport::Last,"CA PMT sent");ack();
    push(session::apdu(3,0x9f8033,{0,43,0xc1,0x81}));check(!c.reply(),"foreign service ignored");
    push(session::apdu(3,0x9f8033,{0,42,0xc3,0x81}));check(!c.reply(),"foreign version ignored");
    push(session::apdu(3,0x9f8033,{0,42,0xc1,0x81}));check(c.reply()&&c.reply()->programEnable==0x81,"matched reply");
    check(c.mmiCommand(ServiceController::MmiAction::Enter,0,{},error),"enter menu while selected");
    drain(1);
    check(c.program()==42,"MMI preserves selected program");
    Bytes mmiOpen{0x91,4};session::put32(mmiOpen,session::MmiResource);push(mmiOpen);drain(1);
    push(session::apdu(4,session::MmiEnquiry,{1,4,'P'}));
    check(c.mmiPrompt().pending,"controller exposes prompt");
    check(c.mmiCommand(ServiceController::MmiAction::Answer,0,{'1','2','3','4'},error),"answer");
    drain(1);check(!c.mmiPrompt().pending&&c.program()==42,"answer retains program");
    check(c.stopProgram(),"stop");tick();wire=take();check(wire[2]==transport::Last,"release sent");ack();tick();
    check(c.program()==0&&c.requestClose(),"program cleared");tick();check(take()[2]==transport::Delete,"delete");
    rx({0,1,0x85,1,1});check(c.closed()&&!c.ready(),"closed");
    ScramblingSample sample;std::array<std::uint8_t,188> packet{};packet[0]=0x47;packet[1]=1;packet[3]=0x90;
    sample.observe(packet.data(),packet.size(),{256});packet[3]=0x10;sample.observe(packet.data(),packet.size(),{256});
    sample.observe(packet.data(),3,{256});sample.observe(packet.data(),packet.size(),{257});
    check(sample.clear==1&&sample.scrambled==1&&sample.invalid==1,"scrambling sample");
    LinuxCiLink link;check(!link.open(-1,-1,error),"invalid device rejected");
    c.disconnected("test removal");check(!c.ready()&&!c.error().empty(),"removal invalidation");
    std::cout<<"Hardware CI service control PASS\n";
}
