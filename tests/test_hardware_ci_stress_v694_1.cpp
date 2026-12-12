#include "media/HardwareCiStream.h"
#include "media/HardwareCiArchive.h"
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <thread>
#include <vector>
using namespace dvbstreamer5::media::hardware_ci;
static void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<"\n";std::exit(1);}}
template<class F> static bool until(F f){
    const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(3);
    while(std::chrono::steady_clock::now()<end){if(f())return true;std::this_thread::sleep_for(std::chrono::milliseconds(5));}
    return f();
}
int main(){
    // No PMT is ever fed. The real worker remains before CA open.
    CamDeviceWorker worker(-1,-1,"synthetic",1,0);
    auto anchor=std::make_shared<CamClient>(42);anchor->waitSeconds=0;std::string err;
    check(worker.attach(anchor,"synthetic",1,err),"anchor admission");
    check(!worker.attach(anchor,"synthetic",1,err),"duplicate consumer rejected");
    std::atomic<unsigned> accepted{0};std::atomic<bool> good{true},done{false};
    std::thread observer([&]{
        while(!done){
            auto s=worker.mmiStatus();
            if(s["reserved_services"].asUInt()>1||s["active_clients"].asUInt()>32)good=false;
            auto m=worker.monitoringStatus();
            if(m["used"].asUInt()>1)good=false;
            (void)worker.capabilityAudit();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    });
    std::vector<std::thread> threads;
    for(unsigned i=0;i<8;++i)threads.emplace_back([&]{
        for(unsigned j=0;j<40;++j){
            auto c=std::make_shared<CamClient>(42);c->waitSeconds=0;std::string e;
            if(!worker.attach(c,"synthetic",1,e)){good=false;continue;}
            ++accepted;worker.detach(c);
            if(!c->detached||c->forwarding())good=false;
        }
    });
    for(auto& t:threads)t.join();done=true;observer.join();
    check(good&&accepted==320&&worker.count()==1,"concurrent attach detach and monitoring");
    std::vector<std::shared_ptr<CamClient>> waiting;
    for(unsigned i=0;i<64;++i){
        auto c=std::make_shared<CamClient>(100+i);c->waitSeconds=120;
        check(worker.attach(c,"synthetic",1,err),"queue admission");waiting.push_back(c);
    }
    auto overflow=std::make_shared<CamClient>(200);overflow->waitSeconds=120;
    check(!worker.attach(overflow,"synthetic",1,err),"queue bounded");
    check(!worker.attach(waiting.front(),"synthetic",1,err),"duplicate queued consumer rejected");
    check(worker.mmiStatus()["waiting_clients"].asUInt()==64,"queue count");
    for(unsigned i=1;i<waiting.size();++i)worker.detach(waiting[i]);
    worker.detach(anchor);
    check(until([&]{return worker.count()==1&&worker.mmiStatus()["waiting_clients"].asUInt()==0;}),"promote after release");
    worker.detach(waiting[0]);
    check(until([&]{return !worker.mmiStatus()["worker_active"].asBool();}),"idle worker retires");
    check(worker.count()==0&&!worker.attach(overflow,"synthetic",1,err),"closing worker rejects admission");

    MmiMailbox mailbox;
    for(unsigned round=0;round<12;++round){
        mailbox.enable(false);mailbox.enable(true);
        MmiCommand cmd;cmd.revision=std::stoull(mailbox.status()["revision"].asString());
        std::atomic<unsigned> wins{0};threads.clear();
        for(unsigned i=0;i<16;++i)threads.emplace_back([&]{if(mailbox.put(cmd))++wins;});
        for(auto& t:threads)t.join();
        MmiCommand out;
        check(wins==1&&mailbox.take(out),"one winning MMI request");
        mailbox.complete(out.id,true);
        check(!mailbox.put(cmd),"completed revision rejected");
        mailbox.enable(false);check(!mailbox.take(out),"disabled mailbox drained");
    }
    char dir[]="/tmp/dvb-ci-stress-XXXXXX";check(::mkdtemp(dir)!=nullptr,"temporary directory");
    const auto file=std::filesystem::path(dir)/"hardware-ci-history.json";
    const std::string invalid="{broken";
    {std::ofstream out(file);out<<invalid;}
    CamArchive archive;archive.initialize(dir);archive.persist();
    std::ifstream in(file);std::string text((std::istreambuf_iterator<char>(in)),{});
    check(text==invalid&&!archive.report(24,CamArchive::wall())["storage_error"].asString().empty(),"corrupt archive preserved");
    std::filesystem::remove_all(dir);
    std::cout<<"Hardware CI concurrent lifecycle, 64-entry queue, 192 MMI submissions, archive preservation PASS\n";
}
