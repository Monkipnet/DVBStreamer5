#pragma once
#include "media/HardwareCiTransport.h"
#include <array>
#include <map>
#include <utility>
namespace dvbstreamer5::media::hardware_ci::session {
using transport::Bytes;
inline constexpr std::uint32_t ResourceManager=0x00010041, ApplicationInfo=0x00020041, ConditionalAccess=0x00030041;
inline constexpr std::array<std::uint32_t,3> resources{ResourceManager,ApplicationInfo,ConditionalAccess};
inline constexpr std::uint32_t ProfileEnquiry=0x9f8010,Profile=0x9f8011,ProfileChange=0x9f8012,
    ApplicationEnquiry=0x9f8020,ApplicationReply=0x9f8021,CaEnquiry=0x9f8030,CaReply=0x9f8031;
inline void put16(Bytes& b,std::uint16_t x){b.push_back(x>>8);b.push_back(x&255);}
inline void put32(Bytes& b,std::uint32_t x){put16(b,x>>16);put16(b,x&65535);}
inline std::uint16_t get16(const Bytes& b,std::size_t i){return (std::uint16_t(b[i])<<8)|b[i+1];}
inline std::uint32_t get32(const Bytes& b,std::size_t i){return (std::uint32_t(get16(b,i))<<16)|get16(b,i+2);}
inline Bytes apdu(std::uint16_t id,std::uint32_t tag,const Bytes& data={}){
    if(!id||data.size()>transport::kMessage-10||tag>0xffffff)return {};
    Bytes out{0x90,2};put16(out,id);
    out.push_back(tag>>16);out.push_back(tag>>8);out.push_back(tag&255);
    transport::length(out,data.size());out.insert(out.end(),data.begin(),data.end());return out;
}
struct Application {
    bool received=false;std::uint8_t type=0;std::uint16_t manufacturer=0,code=0;
    // Raw DVB text bytes; do not interpret as UTF-8 or render as HTML.
    Bytes menuText;
};
struct CaPmtReply {
    std::uint16_t program=0;
    std::uint8_t versionCurrent=0,programEnable=0;
    std::map<std::uint16_t,std::uint8_t> streams;
};
inline bool parseCaPmtReply(const Bytes& b,CaPmtReply& out){
    if(b.size()<4||(b.size()-4)%3||b.size()>1024||!get16(b,0))return false;
    CaPmtReply r;r.program=get16(b,0);r.versionCurrent=b[2];r.programEnable=b[3];
    for(std::size_t i=4;i<b.size();i+=3){
        const auto pid=static_cast<std::uint16_t>(get16(b,i)&0x1fff);
        if(pid==0x1fff||!r.streams.emplace(pid,b[i+2]).second)return false;
    }
    out=std::move(r);return true;
}
struct Info {
    bool profileReceived=false,profileSent=false,caReceived=false;
    std::vector<std::uint32_t> moduleResources;
    Application application;
    std::vector<std::uint16_t> caids;
};
inline constexpr std::uint32_t MmiResource=0x00400041,MmiDisplayControl=0x9f8801,MmiDisplayReply=0x9f8802,
    MmiEnquiry=0x9f8807,MmiAnswer=0x9f8808,MmiClose=0x9f8800;
struct MmiPrompt {bool pending=false,blind=false;std::uint8_t length=0;Bytes text;};
struct Result {std::vector<Bytes> outgoing;std::string error;std::vector<CaPmtReply> replies;};
class Manager {
public:
    explicit Manager(bool enableMmi=false):mmiEnabled_(enableMmi){}
    const MmiPrompt& prompt()const{return prompt_;}
    Result answerMmi(const Bytes& answer,bool cancel=false){
        const auto id=sessionFor(MmiResource);
        if(!id||!prompt_.pending||(cancel?!answer.empty():answer.size()!=prompt_.length))return reject("invalid MMI answer");
        Bytes data{static_cast<std::uint8_t>(cancel?0:1)};data.insert(data.end(),answer.begin(),answer.end());
        prompt_=MmiPrompt{};return Result{{apdu(id,MmiAnswer,data)},{}};
    }
    const Info& info()const{return info_;}
    std::size_t size()const{return sessions_.size();}
    std::uint16_t sessionFor(std::uint32_t resource)const{
        for(const auto& p:sessions_)if(p.second.resource==resource&&!p.second.closing)return p.first;
        return 0;
    }
    bool discoveryComplete()const{
        return sessionFor(ResourceManager)&&sessionFor(ApplicationInfo)&&sessionFor(ConditionalAccess)&&
            info_.profileReceived&&info_.profileSent&&info_.application.received&&info_.caReceived;
    }
    void reset(){sessions_.clear();info_=Info{};prompt_=MmiPrompt{};}
    // Consume one complete reassembled SPDU. Commit changes only if all
    // contained APDUs validate, so a truncated suffix cannot alter state.
    Result receive(const Bytes& pdu){
        if(pdu.size()<2||pdu.size()>transport::kMessage)return reject("invalid SPDU size");
        Manager next=*this;Result r;
        if(!next.process(pdu,r))return reject("invalid or unsupported SPDU/APDU");
        *this=std::move(next);return r;
    }
    Result close(std::uint16_t id){
        auto it=sessions_.find(id);
        if(it==sessions_.end()||it->second.closing)return reject("unknown or closing session");
        it->second.closing=true;
        Bytes b{0x95,2};put16(b,id);return Result{{std::move(b)},{}};
    }
private:
    struct Session {std::uint32_t resource;bool closing=false;bool enquiryPending=true;};
    std::map<std::uint16_t,Session> sessions_;
    Info info_;
    bool mmiEnabled_=false;MmiPrompt prompt_;
    static Result reject(const char* msg){return Result{{},msg};}
    static void emit(Result& r,std::uint16_t id,std::uint32_t tag,const Bytes& data={}){
        r.outgoing.push_back(apdu(id,tag,data));
    }
    void clearResource(std::uint32_t resource){
        if(resource==MmiResource)prompt_=MmiPrompt{};
        else if(resource==ResourceManager){info_.profileReceived=false;info_.profileSent=false;info_.moduleResources.clear();}
        else if(resource==ApplicationInfo)info_.application=Application{};
        else if(resource==ConditionalAccess){info_.caReceived=false;info_.caids.clear();}
    }
    void erase(std::uint16_t id){
        const auto it=sessions_.find(id);
        if(it!=sessions_.end()){clearResource(it->second.resource);sessions_.erase(it);}
    }
    bool process(const Bytes& b,Result& r){
        std::size_t pos=1,n=0;
        if(!transport::readLength(b,pos,n)||n>b.size()-pos)return false;
        const auto tag=b[0];
        if(tag==0x91){ // CAM requests host resource
            if(n!=4||pos+n!=b.size())return false;
            const auto resource=get32(b,pos);
            std::uint8_t status=0xf0;std::uint16_t id=0;
            if(std::find(resources.begin(),resources.end(),resource)!=resources.end()||(mmiEnabled_&&resource==MmiResource)){
                // One session per resource in this stage. Reject duplicates.
                const auto used=std::any_of(sessions_.begin(),sessions_.end(),[&](const auto& p){return p.second.resource==resource;});
                status=0xf3;
                if(!used){
                    for(std::uint16_t i=1;i<=16;++i)if(!sessions_.count(i)){id=i;break;}
                    if(id){status=0;clearResource(resource);sessions_.emplace(id,Session{resource});}
                }
            }
            Bytes reply{0x92,7,status};put32(reply,resource);put16(reply,id);
            r.outgoing.push_back(std::move(reply));
            if(id&&resource!=MmiResource)emit(r,id,resource==ResourceManager?ProfileEnquiry:resource==ApplicationInfo?ApplicationEnquiry:CaEnquiry);
            return true;
        }
        if(tag==0x95){
            if(n!=2||pos+n!=b.size())return false;
            const auto id=get16(b,pos);const bool found=sessions_.count(id)!=0;
            Bytes reply{0x96,3,static_cast<std::uint8_t>(found?0:0xf0)};put16(reply,id);
            erase(id);r.outgoing.push_back(std::move(reply));return true;
        }
        if(tag==0x96){
            if(n!=3||pos+n!=b.size())return false;
            const auto status=b[pos];const auto id=get16(b,pos+1);
            const auto it=sessions_.find(id);
            if(it==sessions_.end()||!it->second.closing||(status!=0&&status!=0xf0))return false;
            erase(id);return true;
        }
        if(tag!=0x90||n!=2||pos+n>=b.size())return false;
        const auto id=get16(b,pos);pos+=2;
        auto it=sessions_.find(id);
        if(it==sessions_.end()||it->second.closing)return false;
        unsigned count=0;
        while(pos<b.size()){
            if(++count>16||b.size()-pos<4||b[pos]!=0x9f)return false;
            const std::uint32_t a=(std::uint32_t(b[pos])<<16)|(std::uint32_t(b[pos+1])<<8)|b[pos+2];pos+=3;
            if(!transport::readLength(b,pos,n)||n>b.size()-pos||n>4096)return false;
            Bytes data(b.begin()+pos,b.begin()+pos+n);pos+=n;
            if(!application(id,it->second,a,data,r))return false;
        }
        return true;
    }
    bool application(std::uint16_t id,Session& s,std::uint32_t tag,const Bytes& b,Result& r){
        if(s.resource==MmiResource){
            if(tag==MmiDisplayControl&&b==Bytes{1,1}){emit(r,id,MmiDisplayReply,{1,1});return true;}
            if(tag==MmiEnquiry&&b.size()>=2&&b.size()<=1024&&(b[0]&0xfe)==0){
                prompt_=MmiPrompt{true,(b[0]&1)!=0,b[1],Bytes(b.begin()+2,b.end())};return true;
            }
            return false;
        }
        if(s.resource==ResourceManager){
            if(tag==ProfileEnquiry&&b.empty()){
                Bytes data;for(auto resource:resources)put32(data,resource);if(mmiEnabled_)put32(data,MmiResource);
                emit(r,id,Profile,data);info_.profileSent=true;return true;
            }
            if(tag==Profile&&b.size()%4==0&&b.size()<=256&&s.enquiryPending){
                info_.moduleResources.clear();
                for(std::size_t i=0;i<b.size();i+=4)info_.moduleResources.push_back(get32(b,i));
                info_.profileReceived=true;s.enquiryPending=false;emit(r,id,ProfileChange);return true;
            }
            if(tag==ProfileChange&&b.empty()){
                info_.profileReceived=false;info_.moduleResources.clear();
                if(!s.enquiryPending){s.enquiryPending=true;emit(r,id,ProfileEnquiry);}
                return true;
            }
        }else if(s.resource==ApplicationInfo&&tag==ApplicationReply&&s.enquiryPending){
            if(b.size()<6||b.size()!=std::size_t(b[5])+6)return false;
            info_.application=Application{true,b[0],get16(b,1),get16(b,3),Bytes(b.begin()+6,b.end())};
            s.enquiryPending=false;return true;
        }else if(s.resource==ConditionalAccess&&tag==0x9f8033){
            CaPmtReply reply;
            if(!parseCaPmtReply(b,reply))return false;
            r.replies.push_back(std::move(reply));return true;
        }else if(s.resource==ConditionalAccess&&tag==CaReply){
            if(b.size()%2||b.size()>256)return false;
            auto& ids=info_.caids;ids.clear();
            for(std::size_t i=0;i<b.size();i+=2)ids.push_back(get16(b,i));
            std::sort(ids.begin(),ids.end());ids.erase(std::unique(ids.begin(),ids.end()),ids.end());
            info_.caReceived=true;s.enquiryPending=false;return true;
        }
        return false;
    }
};
} // namespace
