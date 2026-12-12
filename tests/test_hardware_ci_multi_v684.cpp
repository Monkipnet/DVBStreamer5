#include "media/HardwareCiStream.h"
#include <array>
#include <cstdlib>
#include <iostream>
using namespace dvbstreamer5::media::hardware_ci;
static void check(bool ok,const char* msg){if(!ok){std::cerr<<msg<<'\n';std::exit(1);}}
static Bytes pmt(std::uint16_t sid=42,std::uint8_t version=0xc1){
    Bytes p{2,0xb0,0,static_cast<std::uint8_t>(sid>>8),static_cast<std::uint8_t>(sid),version,0,0,0xe1,0,0xf0,12,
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
    ServiceController c(0,2);std::uint64_t now=0;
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
    open(session::ResourceManager);
    push(session::apdu(1,session::Profile,{}));drain(1);
    push(session::apdu(1,session::ProfileEnquiry));drain(1);
    open(session::ApplicationInfo);
    push(session::apdu(2,session::ApplicationReply,{1,0,1,0,2,1,'X'}));
    open(session::ConditionalAccess);
    push(session::apdu(3,session::CaReply,{6,4}));
    auto sendManagement=[&](std::uint8_t mode,std::uint16_t sid,std::uint8_t command){
        tick();const auto wire=take();std::vector<transport::Object> objects;
        check(transport::decode(wire,0,1,objects)&&objects.size()==1&&objects[0].tag==transport::Last,"CA PMT TPDU");
        const auto& body=objects[0].data;
        check(body.size()>15&&body[0]==0x90&&body[4]==0x9f&&body[6]==0x32,"CA PMT SPDU");
        std::size_t pos=7,len=0;check(transport::readLength(body,pos,len)&&pos+len==body.size(),"CA PMT BER");
        check(body[pos]==mode&&session::get16(body,pos+1)==sid&&body[pos+6]==command,"CA PMT list management and command");
        ack();
    };
    check(c.ready()&&c.select(pmt(),error),"first select");
    sendManagement(3,42,1);
    check(c.select(pmt(43),error),"second select");
    sendManagement(4,43,1);
    check(c.programCount()==2&&!c.select(pmt(44),error)&&!c.select(pmt(),error),"capacity and duplicate");
    push(session::apdu(3,0x9f8033,{0,43,0xc1,0x81}));
    check(c.reply(43)&&!c.reply(42),"reply isolation");
    check(c.update(pmt(42,0xc3),error),"PMT update");
    sendManagement(5,42,1);
    push(session::apdu(3,0x9f8033,{0,42,0xc1,0x81}));
    check(!c.reply(42)&&c.reply(43),"old version ignored");
    push(session::apdu(3,0x9f8033,{0,42,0xc3,0x81}));
    check(c.reply(42)&&c.reply(43),"both replies");
    check(c.stopProgram(42),"release first");sendManagement(5,42,4);tick();
    check(!c.contains(42)&&c.contains(43)&&c.ready()&&c.reply(43),"remaining service preserved");
    check(c.select(pmt(44),error),"reuse freed capacity");sendManagement(4,44,1);
    check(c.stopProgram(43),"release second");sendManagement(5,43,4);tick();
    check(c.stopProgram(44),"release third");sendManagement(5,44,4);tick();
    check(c.programCount()==0&&c.requestClose(),"close empty CAM");
    tick();check(take()[2]==transport::Delete,"delete");
    rx({0,1,0x85,1,1});check(c.closed(),"closed");
    CamAdmission admission("adapter0:frontend0|RF",2);
    check(admission.add("adapter0:frontend0|RF",2,42,error),"reserve first");
    check(!admission.add("other RF",2,43,error),"reject another transponder");
    check(!admission.add("adapter0:frontend0|RF",1,43,error),"reject inconsistent limit");
    check(admission.add("adapter0:frontend0|RF",2,42,error)&&admission.size()==1&&admission.consumers(42)==2,"shared SID consumes one slot");
    check(admission.add("adapter0:frontend0|RF",2,43,error),"reserve second");
    check(!admission.add("adapter0:frontend0|RF",2,44,error),"reservation capacity");
    admission.remove(42);check(admission.consumers(42)==1&&!admission.add("adapter0:frontend0|RF",2,44,error),"remaining owner retains reservation");
    admission.remove(42);check(admission.add("adapter0:frontend0|RF",2,44,error),"reuse reservation after last consumer");
    CamCandidate a;a.adapter=4;a.device=0;a.slot=0;a.limit=2;a.used=2;a.consumers=1;
    a.ready=a.routeAllowed=a.sameTune=true;a.caids={0x604};
    CamCandidate b=a;b.slot=1;b.used=0;b.consumers=0;
    CamCandidate bad=a;bad.slot=2;bad.sameTune=false;
    auto ranked=rankCamCandidates({b,bad,a},{0x604});
    check(ranked.size()==2&&ranked[0].slot==0,"reuse SID before empty CAM");
    a.consumers=0;check(!camCandidateEligible(a,{0x604}),"full CAM rejected for new SID");
    check(!camCandidateEligible(b,{0x500})&&!camCandidateEligible(b,{}),"incompatible or unknown CAID");
    b.routeAllowed=false;check(!camCandidateEligible(b,{0x604}),"unapproved route");
    b.routeAllowed=true;b.releasing=true;check(!camCandidateEligible(b,{0x604}),"release pending");
    check(StreamCam::recommendCam(-1,"RF",42,{0x604})["candidates"].empty(),"no live candidates");
    check(camSidInList("42,43",42)&&!camSidInList("142,420",42),"exact priority SID");
    auto qa=std::make_shared<CamClient>(42),qb=std::make_shared<CamClient>(43),qc=std::make_shared<CamClient>(44);
    CamAdmission waitAdmission("RF",2);
    CamWaitEntry wa{qa,0,0},wb{qb,2,1000},wc{qc,1,2000};
    check(camWaitBefore(wb,wa,waitAdmission,2000),"high priority first");
    check(camWaitBefore(wa,wb,waitAdmission,20000),"aging and FIFO");
    check(!wa.expired(29999)&&wa.expired(30000),"bounded wait");
    check(waitAdmission.add("RF",2,44,error)&&camWaitBefore(wc,wb,waitAdmission,2000),"shared SID preferred");
    check(pmtCaids(pmt())==std::vector<std::uint16_t>({0x100,0x604}),"program CAIDs sorted");
    auto badPmt=pmt();badPmt.back()^=1;
    check(pmtCaids(badPmt).empty(),"bad CRC cannot route");
    check(pmtCaids({}).empty(),"missing PMT cannot route");
    CamWaitEntry custom{qa,1,100,120000};
    check(!custom.expired(120099)&&custom.expired(120100),"per-channel wait timeout");
    StreamCam configured(-1,-1,42,"RF",1,0,"manual",2,120);
    auto cfg=configured.snapshot();
    check(cfg["assignment_mode"].asString()=="manual"&&cfg["priority"].asInt()==2&&cfg["wait_seconds"].asInt()==120,"per-channel CAM policy snapshot");
    check(camReserveForSlot("4:0:0=2,4:0:1=1",4,0,0)==2,"per slot reserve");
    check(camReserveForSlot("4:0:0=2,4:0:0=1",4,0,0)==0&&camReserveForSlot("4:0:0=17",4,0,0)==0,"invalid reserve");
    CamAdmission reserved("RF",3,1);
    check(reserved.add("RF",3,42,error,1)&&reserved.add("RF",3,43,error,0),"ordinary capacity");
    check(!reserved.add("RF",3,44,error,1),"protect last capacity");
    check(reserved.add("RF",3,42,error,0),"shared SID bypasses reserve");
    check(reserved.add("RF",3,44,error,2)&&!reserved.add("RF",3,45,error,2),"high priority respects hard limit");
    reserved.remove(44);check(!reserved.add("RF",3,45,error,0),"reserve restored after release");
    CamCandidate reserveCandidate;reserveCandidate.limit=3;reserveCandidate.used=2;reserveCandidate.reserve=1;
    reserveCandidate.ready=reserveCandidate.routeAllowed=reserveCandidate.sameTune=true;reserveCandidate.caids={0x604};
    check(!camCandidateEligible(reserveCandidate,{0x604},1)&&camCandidateEligible(reserveCandidate,{0x604},2),"planner respects reserve");
    check(StreamCam::allocationStatus()["active_workers"].isArray(),"central allocation snapshot");
    Json::Value rows(Json::arrayValue),row(Json::objectValue);
    row["adapter"]=4;row["device"]=0;row["slot"]=1;row["limit"]=4;row["reserve"]=1;row["route_allowed"]=false;row["mmi_enabled"]=false;rows.append(row);
    SlotPolicies parsed;check(parseSlotPolicies(rows,parsed,error)&&parsed.size()==1,"central slot policy");
    rows.append(row);check(!parseSlotPolicies(rows,parsed,error)&&parsed.size()==1,"reject duplicate without partial apply");
    rows.resize(1);rows[0]["reserve"]=5;check(!parseSlotPolicies(rows,parsed,error),"reserve cannot exceed limit");
    rows[0]["reserve"]=1;rows[0]["route_allowed"]="true";check(!parseSlotPolicies(rows,parsed,error),"strict bool");
    ScramblingSample sample;std::array<std::uint8_t,188> packet{};packet[0]=0x47;packet[1]=1;packet[3]=0x90;
    sample.observe(packet.data(),packet.size(),{256});packet[3]=0x10;sample.observe(packet.data(),packet.size(),{256});
    sample.observe(packet.data(),3,{256});sample.observe(packet.data(),packet.size(),{257});
    check(sample.clear==1&&sample.scrambled==1&&sample.invalid==1,"scrambling sample");
    LinuxCiLink link;check(!link.open(-1,-1,error),"invalid device rejected");
    c.disconnected("test removal");check(!c.ready()&&!c.error().empty(),"removal invalidation");
    std::cout<<"Hardware CI multi-service PASS\n";
}
