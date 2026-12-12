#include "media/HardwareCi.h"
#include "media/HardwareCiCapmt.h"
#include <iostream>
#include <cstdlib>
using namespace dvbstreamer5::media::hardware_ci;
static void check(bool v,const char* what){if(!v){std::cerr<<what<<'\n';std::exit(1);}}
static void crc(Bytes& p){
    const auto n=p.size()+4-3;p[1]=0xb0|(n>>8);p[2]=n&255;
    auto c=mpegCrc(p.data(),p.size());
    for(int i=24;i>=0;i-=8)p.push_back(static_cast<std::uint8_t>(c>>i));
}
int main(){
    int i=-1;
    check(indexOf("adapter2","adapter",i)&&i==2,"adapter index");
    check(indexOf("ca0","ca",i)&&i==0,"ca index");
    check(!indexOf("ca01","ca",i)&&!indexOf("ca256","ca",i)&&!indexOf("../ca0","ca",i),"invalid name");
    check(devices("/nonexistent-dvb-ci-test").empty(),"missing device directory");
    Json::Value cap(Json::objectValue);
    linkCapability(cap,true,1);
    check(cap["experimental_link_control"].asBool()&&!cap["control_supported"].asBool()&&!cap["hardware_verified"].asBool(),"experimental link distinct from verified control");
    check(!cap["ci_plus_authentication_implemented"].asBool()&&cap["ci_plus_module_identification"].asString()=="unverified","link capability does not prove CI+");
    linkCapability(cap,true,0);check(!cap["experimental_link_control"].asBool(),"zero slots");
    linkCapability(cap,true,33);check(!cap["experimental_link_control"].asBool(),"too many slots");
    linkCapability(cap,false,1);check(!cap["experimental_link_control"].asBool(),"unsupported interface");
    auto meta=diagnosticMetadata(Device{4,0,"/dev/dvb/adapter4/ca0"},"/nonexistent-dvb-ci-test");
#ifdef __linux__
    check(!meta["routing_verified"].asBool()&&meta["frontend_candidates"].empty(),"missing sysfs is safe");
#endif
    Bytes p{2,0,0,0,42,0xc1,0,0,0xe1,0,0xf0,9,0x09,4,0x06,0x04,0xe1,0x23,0x52,1,0x01,
            0x1b,0xe1,0,0xf0,0};
    crc(p);Bytes out;std::string e;
    check(caPmt(p,3,1,out,e),"valid CA PMT");
    const Bytes expected{0x9f,0x80,0x32,18,3,0,42,0xc1,0xf0,7,1,0x09,4,0x06,0x04,0xe1,0x23,0x1b,0xe1,0,0xf0,0};
    check(out==expected,"CA PMT exact APDU and descriptor filtering");
    auto bad=p;bad[3]^=1;
    check(!caPmt(bad,3,1,out,e)&&out.empty(),"bad CRC");
    bad=p;bad.pop_back();check(!caPmt(bad,3,1,out,e),"truncated");
    check(!caPmt(p,0,1,out,e),"invalid management");
    Bytes fta{2,0,0,0,42,0xc1,0,0,0xe1,0,0xf0,0,0x1b,0xe1,0,0xf0,0};crc(fta);
    check(!caPmt(fta,3,1,out,e),"FTA not sent to CAM");
    std::cout<<"hardware CI inventory and CA_PMT PASS\n";
}
