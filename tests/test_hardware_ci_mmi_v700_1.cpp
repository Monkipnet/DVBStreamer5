#include "media/HardwareCiLinuxLink.h"
#include <atomic>
#include <iostream>
using namespace dvbstreamer5::media::hardware_ci;
static void check(bool ok,const char* why){
    if(!ok){std::cerr<<why<<std::endl;std::abort();}
}
static std::atomic<int> opens{0};
namespace dvbstreamer5::media::hardware_ci {
// Replace only the physical link in this standalone test executable.
struct SimulatedLink {
    static void initializeRegistry(){}
    std::uint64_t clock=0;
    bool menuSent=false;
    bool open(int,int,std::string&,unsigned){++opens;return true;}
    void close(){}
    CiLinkFailure failure()const{return CiLinkFailure::None;}
    bool pump(ServiceController& c,std::uint64_t now,std::string& error){
        clock=std::max(clock,now);
    auto take=[&](){auto b=c.pendingWrite();check(!b.empty(),"expected wire write");c.written();return b;};
    auto rx=[&](const Bytes& b){check(c.receive(b,++clock),"receive record");};
    auto tick=[&](){check(c.tick(++clock),"tick");};
    auto ack=[&](){rx({0,1,0x80,2,1,0});};
    auto push=[&](const Bytes& p){
        clock+=100;tick();check(take()[2]==transport::Last,"poll");
        rx({0,1,0x80,2,1,0x80});check(take()[2]==transport::Receive,"receive");
        auto b=transport::encode(0,1,transport::Last,p);b.insert(b.end(),{0x80,2,1,0});rx(b);
    };
    auto drain=[&](unsigned count){
        for(unsigned i=0;i<count;++i){tick();check(take()[2]==transport::Last,"session output");ack();}
    };
    auto open=[&](std::uint32_t r){Bytes p{0x91,4};session::put32(p,r);push(p);drain(2);};
    if(c.ready()){
        if(!menuSent&&!c.canChange()){
            drain(1);
            Bytes mmi{0x91,4};session::put32(mmi,session::MmiResource);
            push(mmi);drain(1);
            push(session::apdu(4,session::MmiMenuLast,
                {1,0x9f,0x88,3,1,'T',0x9f,0x88,3,0,0x9f,0x88,3,0,0x9f,0x88,3,1,'A'}));
            menuSent=true;
        }
        return true;
    }
    check(take()[2]==transport::Create,"start");
    rx({0,1,0x83,1,1});

    check(!c.mmiCommand(ServiceController::MmiAction::Enter,0,{},error),"MMI not ready");
    open(session::ResourceManager);
    push(session::apdu(1,session::Profile,{}));drain(1);
    push(session::apdu(1,session::ProfileEnquiry));drain(1);
    open(session::ApplicationInfo);
    push(session::apdu(2,session::ApplicationReply,{1,0,1,0,2,1,'X'}));
    open(session::ConditionalAccess);
    push(session::apdu(3,session::CaReply,{6,4}));

        check(c.ready(),"discovery without PMT");
        return true;
    }
};
}
#define LinuxCiLink SimulatedLink
#include "media/HardwareCiStream.h"
#undef LinuxCiLink
int main(){
    CentralSlotPolicy::instance().initialize({{{4,0,0},{2,0,false,true}}},true);
    auto status=[](){return StreamCam::remoteMmiStatus(4,0,0);};
    auto wait=[](auto pred){
        for(int i=0;i<300;++i){
            if(pred())return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        return false;
    };
    check(!StreamCam::prepareMmi(4,0,1)&&!status()["worker_active"].asBool()&&!opens,"passive and disabled");
    std::vector<std::thread> requests;
    for(int i=0;i<12;++i)requests.emplace_back([]{check(StreamCam::prepareMmi(4,0,0),"prepare");});
    for(auto& t:requests)t.join();
    check(wait([&]{return status()["mmi"]["ready"].asBool();}),"MMI startup");
    auto s=status();
    check(opens==1&&s["mode"]=="mmi_only"&&s["cam_information"]["caids"][0].asUInt()==0x604,"single physical link");
    MmiCommand cmd;std::uint64_t id=0;
    check(!StreamCam::remoteMmiCommand(4,0,0,cmd,id),"stale revision");
    cmd.revision=std::stoull(s["mmi"]["revision"].asString());
    check(StreamCam::remoteMmiCommand(4,0,0,cmd,id),"accept enter");
    check(wait([&]{return status()["mmi"]["request_result"]=="queued_to_transport";}),"send enter");
    std::string err;
    check(wait([&]{return status()["mmi"]["state"]["menu_pending"].asBool();}),"actual menu received");
    StreamCam a(4,0,42,"A"),b(4,0,43,"A"),other(4,0,44,"B"),full(4,0,45,"A");
    check(a.start(err)&&b.start(err)&&!other.start(err)&&!full.start(err),"admission and limit");
    check(!CamTuneClaim::acquire(4,0,"B")&&status()["mode"]=="streaming","cross-slot isolation");
    a.stop();b.stop();
    check(other.start(err)&&opens==1,"rebind after detach without reopening");
    other.stop();
    check(status()["mode"]=="mmi_only","return to MMI");
    std::this_thread::sleep_for(std::chrono::milliseconds(550));
    cmd.action=ServiceController::MmiAction::Close;
    cmd.revision=std::stoull(status()["mmi"]["revision"].asString());
    check(StreamCam::remoteMmiCommand(4,0,0,cmd,id),"close accepted");
    for(int i=0;i<110&&status()["worker_active"].asBool();++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    check(!status()["worker_active"].asBool()&&opens==1,"idle shutdown despite polls");
    std::cout<<"Independent CAM MMI PASS"<<std::endl;
}
