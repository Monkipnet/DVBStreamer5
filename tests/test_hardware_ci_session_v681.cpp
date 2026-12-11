#include "media/HardwareCiSession.h"
#include <cstdlib>
#include <iostream>
using namespace dvbstreamer5::media::hardware_ci::session;
static void check(bool ok,const char* what){if(!ok){std::cerr<<what<<'\n';std::exit(1);}}
static Bytes open(std::uint32_t r){Bytes b{0x91,4};put32(b,r);return b;}
int main(){
    Manager menuManager(true);
    menuManager.receive(open(MmiResource));
    Bytes menu{1,0x9f,0x88,3,1,'T',0x9f,0x88,3,0,0x9f,0x88,3,0,0x9f,0x88,4,1,'A',0x9f,0x88,3,1,'B'};
    Bytes part(menu.begin(),menu.begin()+8),rest(menu.begin()+8,menu.end());
    check(menuManager.receive(apdu(1,MmiMenuMore,part)).error.empty()&&!menuManager.menu().pending,"fragment pending");
    check(!menuManager.receive(apdu(1,MmiListLast,rest)).error.empty(),"mixed fragment rejected");
    check(menuManager.receive(apdu(1,MmiMenuLast,rest)).error.empty()&&menuManager.menu().choices==std::vector<Bytes>{{'A','B'}},"fragmented menu");
    check(!menuManager.chooseMenu(2).error.empty(),"invalid choice");
    check(menuManager.chooseMenu(1).outgoing==std::vector<Bytes>{apdu(1,MmiMenuAnswer,{1})},"menu answer");
    check(!menuManager.chooseMenu(1).error.empty(),"one shot menu answer");
    check(menuManager.receive(apdu(1,MmiListLast,menu)).error.empty()&&menuManager.menu().list,"list");
    check(!menuManager.chooseMenu(1).error.empty(),"list not selectable");
    check(menuManager.closeMmi().outgoing==std::vector<Bytes>{apdu(1,MmiClose,{0})}&&!menuManager.menu().pending,"close MMI");
    Manager enabled(true);
    auto mm=enabled.receive(open(MmiResource));
    check(mm.error.empty()&&mm.outgoing.size()==1&&mm.outgoing[0][2]==0,"opt-in MMI open");
    mm=enabled.receive(apdu(1,MmiDisplayControl,{1,1}));
    check(mm.outgoing==std::vector<Bytes>{apdu(1,MmiDisplayReply,{1,1})},"high level display reply");
    check(enabled.receive(apdu(1,MmiEnquiry,{1,4,'P','I','N'})).error.empty()&&enabled.prompt().blind,"blind enquiry");
    check(!enabled.answerMmi({'1'}).error.empty()&&enabled.prompt().pending,"invalid length");
    mm=enabled.answerMmi({'1','2','3','4'});
    check(mm.outgoing==std::vector<Bytes>{apdu(1,MmiAnswer,{1,'1','2','3','4'})}&&!enabled.prompt().pending,"one shot answer");
    enabled.receive(apdu(1,MmiEnquiry,{0,2,'O','K'}));
    check(enabled.answerMmi({},true).outgoing==std::vector<Bytes>{apdu(1,MmiAnswer,{0})},"cancel enquiry");
    enabled.receive(apdu(1,MmiEnquiry,{1,4}));
    enabled.reset();check(!enabled.prompt().pending,"reset clears prompt");
    Manager m;
    auto r=m.receive(open(ResourceManager));
    check(r.error.empty()&&r.outgoing.size()==2,"RM open");
    check(r.outgoing[0]==Bytes({0x92,7,0,0,1,0,0x41,0,1}),"RM response");
    check(r.outgoing[1]==Bytes({0x90,2,0,1,0x9f,0x80,0x10,0}),"RM enquiry");
    r=m.receive(apdu(1,Profile,{}));
    check(r.error.empty()&&r.outgoing==std::vector<Bytes>{apdu(1,ProfileChange)},"profile received");
    r=m.receive(apdu(1,ProfileEnquiry));
    Bytes advertised;for(auto id:resources)put32(advertised,id);
    check(r.outgoing==std::vector<Bytes>{apdu(1,Profile,advertised)},"advertise implemented resources only");
    r=m.receive(open(ApplicationInfo));
    check(r.error.empty()&&r.outgoing[1]==apdu(2,ApplicationEnquiry),"AI open");
    r=m.receive(open(ConditionalAccess));
    check(r.error.empty()&&r.outgoing[1]==apdu(3,CaEnquiry),"CA open");
    check(!m.discoveryComplete(),"not ready before info");
    r=m.receive(apdu(2,ApplicationReply,{1,0x12,0x34,0x56,0x78,3,'C','A','M'}));
    check(r.error.empty()&&m.info().application.manufacturer==0x1234&&m.info().application.code==0x5678&&m.info().application.menuText==Bytes({'C','A','M'}),"application fields");
    check(!m.receive(apdu(3,CaReply,{0x06})).error.empty()&&!m.info().caReceived,"odd CAID length");
    r=m.receive(apdu(3,CaReply,{0x06,0x04,0x01,0x00,0x06,0x04}));
    check(r.error.empty()&&m.discoveryComplete()&&m.info().caids==std::vector<std::uint16_t>({0x0100,0x0604}),"CAIDs sorted unique");
    auto invalid=apdu(3,CaReply,{0x05,0x00});invalid.push_back(0x9f);
    check(!m.receive(invalid).error.empty()&&m.info().caids.size()==2,"atomic malformed suffix");
    r=m.receive(open(0x00400041));
    check(r.error.empty()&&r.outgoing.size()==1&&r.outgoing[0][2]==0xf0,"unsupported MMI");
    r=m.receive(open(ConditionalAccess));
    check(r.error.empty()&&r.outgoing[0][2]==0xf3&&m.size()==3,"duplicate CA resource");
    check(!m.receive(apdu(1,CaReply,{0,1})).error.empty(),"wrong resource");
    check(!m.receive(apdu(9,CaReply,{0,1})).error.empty(),"unknown session");
    r=m.receive({0x95,2,0,3});
    check(r.outgoing==std::vector<Bytes>{{0x96,3,0,0,3}}&&!m.info().caReceived&&!m.discoveryComplete(),"CAM close clears CAIDs");
    check(m.receive({0x95,2,0,3}).outgoing[0][2]==0xf0,"unknown close response");
    r=m.close(2);check(r.outgoing==std::vector<Bytes>{{0x95,2,0,2}}&&!m.discoveryComplete(),"host close");
    check(m.receive({0x96,3,0,0,2}).error.empty()&&!m.info().application.received,"close acknowledgement");
    check(!m.receive({0x91,0x80,0,1,0,0x41}).error.empty(),"invalid BER");
    m.reset();check(m.size()==0&&!m.discoveryComplete()&&m.info().caids.empty(),"transport loss reset");
    m.receive(open(ApplicationInfo));
    check(!m.receive(apdu(1,ApplicationReply,{1,0,0,0,0,9,'X'})).error.empty()&&!m.info().application.received,"truncated menu text");
    // Exercise the V680/V681 boundary: a CAM opens a session over TPDU,
    // and the two session responses are sent in order, waiting for each ACK.
    namespace tr=dvbstreamer5::media::hardware_ci::transport;
    tr::Connection transport(0,1);Manager sessions;
    transport.start(0);transport.receive({0,1,0x83,1,1},1);
    transport.tick(101);
    auto wire=transport.receive({0,1,0x80,2,1,0x80},102);
    check(wire.write==tr::encode(0,1,tr::Receive),"request incoming SPDU");
    auto frame=tr::encode(0,1,tr::Last,open(ResourceManager));
    frame.insert(frame.end(),{0x80,2,1,0});
    wire=transport.receive(frame,103);
    check(wire.messageReady,"transport hands off SPDU");
    auto response=sessions.receive(wire.message);
    check(response.outgoing.size()==2&&response.error.empty(),"session handoff");
    check(transport.send(response.outgoing[0],104).write==tr::encode(0,1,tr::Last,response.outgoing[0]),"open response sent");
    check(transport.receive({0,1,0x80,2,1,0},105).error.empty(),"response ACK");
    check(transport.send(response.outgoing[1],106).write==tr::encode(0,1,tr::Last,response.outgoing[1]),"profile enquiry sent");
    check(transport.receive({0,1,0x80,2,1,0},107).error.empty(),"enquiry ACK");
    std::cout<<"Hardware CI session PASS\n";
}
