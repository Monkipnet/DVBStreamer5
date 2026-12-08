#include "media/UdpPsiRepeater.h"
#include <iostream>
#include <cstdlib>
#include <vector>
using namespace dvbstreamer5::media::mpegts;
using namespace std::chrono_literals;
static void check(bool b,const char* why){if(!b){std::cerr<<why<<'\n';std::exit(1);}}
static Packet pkt(unsigned pid,unsigned cc=0){
    Packet p{};p.fill(0xff);p[0]=0x47;p[1]=(pid>>8)&31;p[2]=pid&255;p[3]=0x10|cc;return p;
}
static Packet table(unsigned pid,unsigned cc,std::vector<std::uint8_t> s){
    const auto n=s.size()+1U;s[1]=0xb0|((n>>8)&15);s[2]=n&255;
    auto crc=CopyCbrProgramProof::crc(s.data(),s.size());
    for(int i=24;i>=0;i-=8)s.push_back(static_cast<std::uint8_t>(crc>>i));
    Packet p=pkt(pid,cc);p[1]|=0x40;p[4]=0;
    std::copy(s.begin(),s.end(),p.begin()+5);return p;
}
static Packet pat(unsigned cc=0,unsigned version=0,unsigned pmt=1000){
    return table(0,cc,{0,0,0,0,1,static_cast<std::uint8_t>(0xc1|version<<1),0,0,0,1,
        static_cast<std::uint8_t>(0xe0|(pmt>>8)),static_cast<std::uint8_t>(pmt)});
}
static Packet pmt(unsigned cc=0,unsigned pid=1000){
    return table(pid,cc,{2,0,0,0,1,0xc1,0,0,0xe1,2,0xf0,0,0x1b,0xe1,2,0xf0,0});
}
int main(){
    ::unsetenv("DVBSTREAMER5_UDP_PSI_REPEAT");
    ::unsetenv("DVBSTREAMER5_VBR_PSI_REPEAT");
    ::unsetenv("DVBSTREAMER5_VBR_NO_PSI_REPEAT_STREAM_IDS");
    check(!UdpPsiRepeater::vbrEnabledFor("any")&&UdpPsiRepeater::enabled(),"V676 default VBR off CBR on");
    ::setenv("DVBSTREAMER5_VBR_NO_PSI_REPEAT_STREAM_IDS","stream-a, stream-b;stream-c",1);
    check(!UdpPsiRepeater::vbrEnabledFor("stream-ab"),"legacy veto alone cannot enable VBR repetition");
    ::setenv("DVBSTREAMER5_VBR_PSI_REPEAT","1",1);
    check(!UdpPsiRepeater::vbrEnabledFor("stream-a")&&!UdpPsiRepeater::vbrEnabledFor("stream-b")&&!UdpPsiRepeater::vbrEnabledFor("stream-c"),"selected VBR PSI off");
    check(UdpPsiRepeater::vbrEnabledFor("stream-ab")&&UdpPsiRepeater::enabled(),"other VBR and CBR unchanged");
    ::setenv("DVBSTREAMER5_UDP_PSI_REPEAT","0",1);
    check(!UdpPsiRepeater::vbrEnabledFor("other"),"global opt-out retained");
    ::unsetenv("DVBSTREAMER5_UDP_PSI_REPEAT");
    ::unsetenv("DVBSTREAMER5_VBR_NO_PSI_REPEAT_STREAM_IDS");
    ::unsetenv("DVBSTREAMER5_VBR_PSI_REPEAT");
    auto t=UdpPsiRepeater::Clock::time_point{}+10s;
    UdpPsiRepeater r(true);
    const auto media=pkt(258,3),null=pkt(kNullPid);
    Packet a[9]={pat(),pmt(),media,null,null};
    check(r.process(a,5,5,t)==5&&r.ready(),"qualification");
    check(a[3]==null&&a[4]==null,"no early repeats");
    for(int i=1;i<=19;++i){
        a[0]=media;a[1]=null;a[2]=null;
        check(r.process(a,3,3,t+i*50ms)==3,"CBR size");
        check(a[0]==media,"media byte identity");
        check((a[1][3]&15)==(i&15)&&(a[2][3]&15)==(i&15),"synthetic CC wrap");
        check(std::equal(a[1].begin()+4,a[1].end(),pat().begin()+4),"PAT unchanged");
        check(std::equal(a[2].begin()+4,a[2].end(),pmt().begin()+4),"PMT unchanged");
    }
    a[0]=pat(1);a[1]=pmt(1);a[2]=media;
    r.process(a,3,3,t+1000ms);
    check((a[0][3]&15)==4&&(a[1][3]&15)==4,"source CC translated after 19 inserts");
    check(r.stats().patMaxGapUs==50000&&r.stats().pmtMaxGapUs==50000,"50ms gaps");
    a[0]=media;check(r.process(a,1,1,t+1050ms)==1&&a[0]==media,"no NULL no overwrite");
    check(r.stats().noRoom>0,"starvation recorded");
    check(r.process(a,1,9,t+1051ms)==3&&a[0]==media,"VBR append");
    a[0]=pat(2,1,1100);a[1]=media;a[2]=null;
    r.process(a,3,3,t+1100ms);
    check(!r.ready()&&a[2]==null,"PAT transition invalidates old PMT");
    a[0]=pmt(0,1100);a[1]=media;
    r.process(a,2,2,t+1110ms);check(r.ready(),"matching new PMT");
    a[0]=null;a[1]=null;r.process(a,2,2,t+1400ms);
    check(a[0]==null&&a[1]==null,"no stale media repetition");
    a[0]=media;a[1]=null;r.process(a,2,2,t+5s);
    check(!r.ready()&&a[1]==null,"source table expiration");
    // V672: one scarce NULL slot must serve the oldest table, not always PAT.
    UdpPsiRepeater fair(true);
    a[0]=pat();a[1]=pmt();a[2]=media;
    fair.process(a,3,3,t);
    for(int i=1;i<=8;++i){
        a[0]=media;a[1]=null;
        fair.process(a,2,2,t+i*40ms);
        check(a[0]==media,"V672 media unchanged");
        const auto expected=i%2?0U:1000U;
        check((((a[1][1]&31U)<<8U)|a[1][2])==expected,"V672 oldest table first");
    }
    check(fair.stats().patInserted==4&&fair.stats().pmtInserted==4,"V672 fair slots");
    check(fair.stats().patMaxGapUs<=80000&&fair.stats().pmtMaxGapUs<=80000,"V672 bounded fixture gaps");
    UdpPsiRepeater reserved(true);
    a[0]=pat(0,0,3);a[1]=pmt(0,3);a[2]=media;
    reserved.process(a,3,3,t);
    check(!reserved.ready(),"reserved PMT PID still rejected");
    UdpPsiRepeater bad(true);
    a[0]=pat();a[1]=pmt();a[1][10]^=1;a[2]=media;
    bad.process(a,3,3,t);check(!bad.ready(),"CRC gate");
    a[0]=table(0,1,{0,0,0,0,1,0xc1,0,0,0,1,0xe3,0xe8,0,2,0xe4,0x00});
    a[1]=pmt();a[2]=media;bad.process(a,3,3,t+100ms);
    check(!bad.ready(),"MPTS gate");
    UdpPsiRepeater eit(true);
    a[0]=pkt(18);a[1]=null;a[2]=null;
    check(eit.process(a,3,9,t)==3&&a[1]==null&&!eit.ready(),"EIT-only unchanged");
    UdpPsiRepeater off(false);
    a[0]=pat();a[1]=pmt();a[2]=media;
    off.process(a,3,9,t);a[0]=media;a[1]=null;
    check(off.process(a,2,9,t+100ms)==2&&a[1]==null,"disabled byte identity");
    std::cout<<"V671 UDP PSI repetition: PASS\n";
}
