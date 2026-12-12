#include "media/HardwareCiStream.h"
#include "media/HardwareCiArchive.h"
#include <array>
#include <cstdlib>
#include <iostream>
using namespace dvbstreamer5::media::hardware_ci;
static void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
static Bytes section(Bytes p){
    const auto n=p.size()+1;p[1]=0xb0|(n>>8);p[2]=n&255;
    auto c=mpegCrc(p.data(),p.size());for(int i=24;i>=0;i-=8)p.push_back(static_cast<std::uint8_t>(c>>i));return p;
}
static std::array<std::uint8_t,188> packet(int pid,int cc,bool start,const Bytes& bytes){
    std::array<std::uint8_t,188> a{};a.fill(0xff);a[0]=0x47;a[1]=(pid>>8)|(start?0x40:0);a[2]=pid&255;
    const auto n=bytes.size()+(start?1:0);
    check(n<=182,"test payload");a[3]=0x30|cc;a[4]=183-n;
    if(a[4])a[5]=0;
    auto at=5+a[4];if(start)a[at++]=0;
    std::copy(bytes.begin(),bytes.end(),a.begin()+at);return a;
}
int main(){
    CamIncidents incidents;
    Json::Value monitor(Json::objectValue),cam(Json::objectValue),consumer(Json::objectValue);
    cam["adapter"]=4;cam["device"]=0;cam["slot"]=0;cam["ready"]=false;
    consumer["sid"]=42;consumer["forwarding"]=false;consumer["recovery_outage"]["active"]=true;consumer["recovery_outage"]["current_ms"]=0;
    cam["consumers"].append(consumer);consumer["sid"]=43;cam["consumers"].append(consumer);monitor["slots"].append(cam);
    check(incidents.observe(monitor,100,10).empty(),"threshold suppresses initial alarm");
    check(incidents.observe(monitor,105,10).empty(),"threshold not reached");
    check(incidents.observe(monitor,110,10).size()==1,"one alert per slot");
    check(incidents.observe(monitor,115,10).empty(),"deduplicated");
    for(auto& c:monitor["slots"][0]["consumers"]){c["forwarding"]=true;c["recovery_outage"]["active"]=false;}
    monitor["slots"][0]["ready"]=true;
    check(incidents.observe(monitor,120,10).size()==1&&incidents.report()["completed"][0]["sids"].size()==2,"group recovery");
    CamIncidents partial;
    auto& consumers=monitor["slots"][0]["consumers"];
    consumers[0]["recovery_outage"]["active"]=true;consumers[0]["forwarding"]=false;
    consumers[1]=consumers[0];
    monitor["slots"][0]["ready"]=false;
    check(partial.observe(monitor,200,0).size()==1,"grouped duplicate SID incident");
    consumers.resize(1);consumers[0]["recovery_outage"]["active"]=false;consumers[0]["forwarding"]=true;
    monitor["slots"][0]["ready"]=true;
    check(partial.observe(monitor,205,0).size()==1&&!partial.report()["completed"][0]["recovered"].asBool(),"missing consumer is not confirmed recovery");
    CamArchive archive;
    Json::Value observation(Json::objectValue),slot(Json::objectValue);
    slot["adapter"]=4;slot["device"]=0;slot["slot"]=0;slot["ready"]=true;slot["state"]="ready";
    observation["slots"].append(slot);archive.ingest(observation,3590);
    archive.ingest(observation,3650);
    auto archived=archive.report(24,3650);
    check(archived["buckets"].size()==2&&archived["summary"][0]["observed_s"].asUInt64()==60,"hour boundary accounting");
    observation["slots"][0]["ready"]=false;observation["slots"][0]["state"]="recovering";
    archive.ingest(observation,3710);archive.ingest(observation,3770);
    archived=archive.report(24,3770);check(archived["summary"][0]["ready_s"].asUInt64()==120&&archived["summary"][0]["observed_s"].asUInt64()==180,"sampled readiness");
    archive.ingest(observation,4000);check(archive.report(24,4000)["summary"][0]["observed_s"].asUInt64()==180,"unobserved gaps excluded");
    check(CamArchive::retention("7")==7&&CamArchive::retention("99")==30,"bounded retention");
    char tempDir[]="/tmp/dvb-ci-archive-XXXXXX";check(::mkdtemp(tempDir)!=nullptr,"temporary archive directory");
    const auto now=CamArchive::wall();
    CamArchive disk;disk.initialize(tempDir);disk.ingest(observation,now-60);disk.ingest(observation,now);disk.persist();
    CamArchive restored;restored.initialize(tempDir);
    check(restored.report(24,now)["summary"][0]["observed_s"].asUInt64()==60,"archive reload retains observed time");
    std::filesystem::remove_all(tempDir);
    CamHistory history;
    history.observe(1000,true,1,2,0,"ready","none");
    history.observe(6000,false,1,2,1,"recovering","module_missing");
    history.observe(11000,true,2,2,0,"ready","module_missing");
    auto report=history.snapshot();
    check(report["observed_ms"].asUInt64()==10000&&report["ready_ms"].asUInt64()==5000,"observed readiness intervals");
    check(report["events"].size()==3&&report["samples"].size()==3,"history transitions and samples");
    for(unsigned i=0;i<200;++i)history.observe(16000+5000ULL*i,i%2,1,2,0,i%2?"ready":"recovering","none");
    report=history.snapshot();check(report["events"].size()==64&&report["samples"].size()==120,"history bounded");
    check(StreamCam::monitoringReport()["slots"].isArray(),"central diagnostic report");
    CamOutage duration;
    duration.begin(false,100);check(!duration.active(),"startup is not outage");
    duration.begin(true,200);duration.begin(true,500);
    check(duration.current(1200)==1000,"retries preserve original start");
    duration.restored(1500);duration.restored(1600);
    check(duration.snapshot(1600)["completed_count"].asUInt64()==1&&duration.snapshot(1600)["last_ms"].asUInt64()==1300,"single completed outage");
    duration.begin(true,2000);duration.restored(2500);
    check(duration.snapshot(2600)["completed_total_ms"].asUInt64()==1800&&duration.snapshot(2600)["max_ms"].asUInt64()==1300,"outage totals and max");
    CamRecoveryBudget budget;
    check(budget.begin(100)&&budget.begin(200)&&budget.begin(300)&&!budget.begin(400),"three recovery cycles");
    budget.observe(true,1000);budget.observe(true,60999);check(budget.cycles()==3,"not yet stable");
    budget.observe(true,61000);check(budget.cycles()==0&&budget.begin(61001),"stable CAM renews budget");
    budget.observe(true,62000);budget.observe(false,100000);budget.observe(true,120000);
    check(budget.cycles()==1,"unstable interval does not renew budget");
    check(CamRecoveryBudget::delayMs(0)==500&&CamRecoveryBudget::delayMs(100)==4000,"bounded backoff");
    session::Info info;
    info.application.received=true;info.application.manufacturer=123;info.application.menuText={65,0xff,66};
    info.caids={0x604,0x500};info.caReceived=true;
    auto d=camInformation(info,true,2,true);
    check(d["menu_text_ascii"].asString()=="A?B"&&d["menu_text_hex"].asString()=="41FF42","safe DVB text");
    check(d["manufacturer_id"].asUInt()==123&&d["caids"].size()==2&&d["selected_program_count"].asUInt()==2,"CAM info snapshot");
    CamClient client(42);client.information=d;client.invalidateSelection();
    check(!client.information["session_ready"].asBool()&&client.information["caids"].empty(),"recovery clears stale CAM info");
    check(mmiSlotAllowed("4:0:0,5:1:2",4,0,0)&&mmiSlotAllowed("4:0:0,5:1:2",5,1,2),"explicit MMI slots");
    check(!mmiSlotAllowed("14:0:0,4:0:01",4,0,0)&&!mmiSlotAllowed("*",4,0,0)&&!mmiSlotAllowed("",4,0,0),"no partial or wildcard slot");
    check(!mmiProxyPolicy(true,true,false,"https"),"spoofed forwarded scheme denied");
    check(!mmiProxyPolicy(false,true,true,"https"),"proxy opt-in required");
    check(!mmiProxyPolicy(true,false,true,"https"),"nonlocal proxy denied");
    check(!mmiProxyPolicy(true,true,true,"http"),"plaintext denied");
    check(mmiProxyPolicy(true,true,true,"https"),"verified local HTTPS policy");
    MmiIdleTimer idle;idle.observe(true,100);
    check(!idle.expired(60099)&&idle.expired(60100),"MMI idle boundary");
    idle.activity(60100);check(!idle.expired(60101),"MMI action renews timer");
    idle.observe(false,60102);check(!idle.expired(200000),"closed dialog clears timeout");
    MmiMailbox box;MmiCommand cmd,out;
    check(!box.put(cmd),"disabled mailbox");
    box.enable(true);auto revision=box.status()["revision"].asString();cmd.revision=std::stoull(revision);
    check(box.put(cmd)&&!box.put(cmd),"one outstanding command");
    box.enable(false);box.enable(true);
    check(!box.take(out)&&!box.put(cmd),"old revision rejected");
    cmd.revision=std::stoull(box.status()["revision"].asString());
    std::uint64_t accepted=0;
    check(box.put(cmd,&accepted)&&box.take(out)&&accepted==out.id,"new revision accepted with request ID");
    check(!box.put(cmd),"in-flight rate limit");
    box.complete(out.id,true);
    check(box.status()["revision"].asString()!=std::to_string(cmd.revision),"completion invalidates revision");check(box.status()["request_result"].asString()=="queued_to_transport","result status");
    box.enable(false);box.enable(true);
    Json::Value state(Json::objectValue);state["title_hex"]="41";box.publish(state);
    cmd.revision=std::stoull(box.status()["revision"].asString());check(box.put(cmd),"menu command");
    state["title_hex"]="42";box.publish(state);check(!box.take(out),"same length changed menu invalidates command");
    std::uint64_t missingId=0;check(!StreamCam::remoteMmiCommand(-1,-1,0,cmd,missingId),"missing worker rejected");
    ProgramTable t(42);
    auto pat=section({0,0,0,0,1,0xc1,0,0,0,42,0xe1,0x10});
    auto pmt=section({2,0,0,0,42,0xc1,0,0,0xe1,0,0xf0,6,9,4,6,4,0xe1,0x23,0x1b,0xe1,0,0xf0,0});
    auto a=packet(0x110,0,true,pmt);t.push(a.data());check(t.pmt().empty(),"PMT before PAT ignored");
    a=packet(0,0,true,pat);t.push(a.data());
    auto bad=pmt;bad.back()^=1;a=packet(0x110,0,true,bad);t.push(a.data());check(t.pmt().empty(),"bad CRC");
    Bytes first(pmt.begin(),pmt.begin()+9),last(pmt.begin()+9,pmt.end());
    a=packet(0x110,1,true,first);t.push(a.data());a=packet(0x110,3,false,last);t.push(a.data());check(t.pmt().empty(),"CC gap");
    a=packet(0x110,4,true,first);t.push(a.data());a=packet(0x110,5,false,last);t.push(a.data());
    check(t.pmt()==pmt&&t.pids()==std::vector<std::uint16_t>{256},"split PMT assembled");
    auto changed=section({0,0,0,0,1,0xc3,0,0,0,42,0xe1,0x11});
    a=packet(0,1,true,changed);t.push(a.data());check(t.pmt().empty(),"PAT remap invalidates PMT");
    CamClient recovered(42),peer(42),other(43);
    for(auto* c:{&recovered,&peer,&other}){c->forward=true;c->selected=pmt;c->clearRun=20;}
    recovered.table.push(packet(0,0,true,pat).data());
    recovered.table.push(packet(0x110,0,true,pmt).data());
    recovered.invalidateSelection();peer.invalidateSelection();
    check(!recovered.forwarding()&&!peer.forwarding()&&other.forwarding(),"affected consumers closed, independent consumer untouched");
    check(recovered.table.pmt().empty()&&recovered.selected.empty()&&recovered.clearRun==0&&recovered.outage.active(),"fresh PMT and clear evidence required");
    recovered.table.push(packet(0,0,true,pat).data());
    recovered.table.push(packet(0x110,0,true,pmt).data());
    check(recovered.table.pmt()==pmt&&!recovered.forwarding(),"fresh PMT alone cannot open forwarding");
    StreamCam cam(-1,-1,42);
    check(cam.snapshot()["status"].asString()=="waiting_pmt"&&!cam.forwarding(),"initial state");
    cam.requestStop();check(!cam.observe(a.data(),a.size()),"stopped observer");
    std::cout<<"Hardware CI stream integration PASS\n";
}
