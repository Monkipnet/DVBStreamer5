#pragma once
#include "media/HardwareCiLinuxLink.h"
#include "media/HardwareCiSlotPolicy.h"
#include "media/HardwareCiHistory.h"
#include "media/HardwareCiCapabilityAudit.h"
#include <atomic>
#include <chrono>
#include <mutex>
#include <functional>
#include <thread>
#include <condition_variable>
#include <memory>
#include <map>
#include <tuple>
#include <cstdlib>
namespace dvbstreamer5::media::hardware_ci {
// Input is the aligned full MPTS from SharedDvbInputPool, before remapping.
// Only CRC-valid current PAT and single-section PMT for the configured SID.
class ProgramTable {
    struct Section {
        Bytes bytes;std::size_t expected=0;int cc=-1;
        void reset(){bytes.clear();expected=0;}
        template<class F> void append(const std::uint8_t* p,std::size_t n,bool start,F f){
            while(n){
                if(bytes.empty()&&(!start||*p==0xff))return;
                const auto count=std::min(n,expected?expected-bytes.size():3-bytes.size());
                bytes.insert(bytes.end(),p,p+count);p+=count;n-=count;
                if(!expected&&bytes.size()==3){
                    expected=3+((std::size_t(bytes[1]&15)<<8)|bytes[2]);
                    if(expected<8||expected>1024){reset();return;}
                }
                if(expected&&bytes.size()==expected){f(bytes);reset();}
            }
        }
        template<class F> void push(const std::uint8_t* p,F f){
            if((p[1]&0x80)||(p[3]&0xc0)||!(p[3]&0x10)){reset();cc=-1;return;}
            std::size_t pos=4;
            if(p[3]&0x20){pos+=1+p[4];if(pos>=188){reset();cc=-1;return;}
                if(p[4]&&p[5]&0x80){reset();cc=-1;}}
            const int next=p[3]&15;
            if(cc==next)return;
            if(cc>=0&&next!=((cc+1)&15))reset();
            cc=next;
            if(p[1]&0x40){
                const auto pointer=p[pos++];
                if(pointer>188-pos){reset();return;}
                if(!bytes.empty())append(p+pos,pointer,false,f);
                reset();pos+=pointer;append(p+pos,188-pos,true,f);
            }else if(!bytes.empty())append(p+pos,188-pos,false,f);
        }
    };
public:
    explicit ProgramTable(std::uint16_t sid):sid_(sid){}
    const Bytes& pmt()const{return pmt_;}
    const std::vector<std::uint16_t>& pids()const{return pids_;}
    void push(const std::uint8_t* p){
        if(p[0]!=0x47)return;
        const auto pid=static_cast<std::uint16_t>(((p[1]&31)<<8)|p[2]);
        if(pid==0)pat_.push(p,[&](const Bytes& s){
            if(s.size()<12||s[0]!=0||(s[1]&0xf0)!=0xb0||!(s[5]&1)||mpegCrc(s.data(),s.size())||(s.size()-12)%4)return;
            for(std::size_t i=8;i+4<=s.size()-4;i+=4)if(session::get16(s,i)==sid_){
                const auto next=static_cast<std::uint16_t>(session::get16(s,i+2)&0x1fff);
                if(next==0||next==0x1fff)return;
                if(next!=pid_){pid_=next;pmtSection_=Section{};pmt_.clear();pids_.clear();}
                return;
            }
        });
        else if(pid_!=0x1fff&&pid==pid_)pmtSection_.push(p,[&](const Bytes& s){
            if(s.size()<16||s[0]!=2||(s[1]&0xf0)!=0xb0||session::get16(s,3)!=sid_||
               !(s[5]&1)||s[6]||s[7]||mpegCrc(s.data(),s.size()))return;
            const auto end=s.size()-4;std::size_t pos=12+(session::get16(s,10)&0xfff);
            if(pos>end)return;
            std::vector<std::uint16_t> ids;
            while(pos<end){
                if(end-pos<5)return;
                const auto n=std::size_t(session::get16(s,pos+3)&0xfff);
                if(n>end-pos-5)return;
                const auto type=s[pos];
                // Known audio/video types; private data not assumed to be AV.
                if(type==1||type==2||type==3||type==4||type==0x0f||type==0x11||type==0x1b||type==0x24||type==0x42||type==0x81||type==0x87)
                    ids.push_back(session::get16(s,pos+1)&0x1fff);
                pos+=5+n;
            }
            pmt_=s;pids_=std::move(ids);
        });
    }
private:
    std::uint16_t sid_,pid_=0x1fff;Section pat_,pmtSection_;Bytes pmt_;std::vector<std::uint16_t> pids_;
};

// Extract CA descriptors from both PMT program and elementary stream loops.
// Reuse the strict CA_PMT validator before walking lengths.
inline std::vector<std::uint16_t> pmtCaids(const Bytes& pmt){
    Bytes checked;std::string error;std::vector<std::uint16_t> ids;
    if(!caPmt(pmt,3,1,checked,error))return ids;
    const auto end=pmt.size()-4;
    auto scan=[&](std::size_t start,std::size_t size){
        for(auto i=start;i<start+size;i+=2+pmt[i+1]){
            if(pmt[i]==9){const auto id=session::get16(pmt,i+2);
                if(id&&std::find(ids.begin(),ids.end(),id)==ids.end())ids.push_back(id);}
        }
    };
    const auto programLength=std::size_t(session::get16(pmt,10)&0xfff);
    scan(12,programLength);
    for(auto i=12+programLength;i<end;){
        const auto n=std::size_t(session::get16(pmt,i+3)&0xfff);scan(i+5,n);i+=5+n;
    }
    std::sort(ids.begin(),ids.end());return ids;
}
// Per-channel data only. The shared device worker owns all CA I/O.
// Copy controller-owned information into a thread-safe per-stream snapshot.
// DVB text is not necessarily UTF-8: preserve exact bytes as hex, and only
// display a plain ASCII approximation (never HTML).
inline Json::Value camInformation(const session::Info& info,bool ready,unsigned programs,bool selected){
    Json::Value v(Json::objectValue);
    v["session_ready"]=ready;v["application_received"]=info.application.received;
    v["ca_info_received"]=info.caReceived;v["profile_received"]=info.profileReceived;
    v["selected_program_count"]=programs;v["program_selected"]=selected;
    v["caids"]=Json::Value(Json::arrayValue);
    for(auto id:info.caids)v["caids"].append(static_cast<unsigned>(id));
    if(info.application.received){
        v["application_type"]=static_cast<unsigned>(info.application.type);
        v["manufacturer_id"]=static_cast<unsigned>(info.application.manufacturer);
        v["manufacturer_code"]=static_cast<unsigned>(info.application.code);
        std::string name,hex;const char* digits="0123456789ABCDEF";
        for(auto b:info.application.menuText){
            name+=b>=32&&b<=126?static_cast<char>(b):'?';
            hex+=digits[b>>4];hex+=digits[b&15];
        }
        v["menu_text_ascii"]=name;v["menu_text_hex"]=hex;
    }
    return v;
}
inline std::uint64_t ciNow(){return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());}
// Measures a detected interruption, not the physical unplug timestamp.
// A second failure during recovery must not restart the outage clock.
class CamOutage {
public:
    void begin(bool wasForwarding,std::uint64_t now){
        if(wasForwarding&&!active_){active_=true;since_=now;}
    }
    void restored(std::uint64_t now){
        if(!active_)return;
        last_=current(now);total_+=last_;maximum_=std::max(maximum_,last_);
        ++completed_;active_=false;
    }
    bool active()const{return active_;}
    std::uint64_t current(std::uint64_t now)const{return active_&&now>=since_?now-since_:0;}
    Json::Value snapshot(std::uint64_t now)const{
        Json::Value v(Json::objectValue);v["active"]=active_;v["current_ms"]=Json::UInt64(current(now));
        v["last_ms"]=Json::UInt64(last_);v["completed_total_ms"]=Json::UInt64(total_);
        v["max_ms"]=Json::UInt64(maximum_);v["completed_count"]=Json::UInt64(completed_);return v;
    }
private:
    bool active_=false;std::uint64_t since_=0,last_=0,total_=0,maximum_=0,completed_=0;
};
class CamWaitDeadline {
public:
    bool expired(bool waiting,std::uint64_t now,std::uint64_t timeout=15000){
        if(!waiting){active_=false;return false;}
        if(!active_||now<since_){active_=true;since_=now;}
        return now-since_>=timeout;
    }
private:
    bool active_=false;std::uint64_t since_=0;
};
struct CamClient {
    explicit CamClient(std::uint16_t id):sid(id),table(id){}
    const std::uint16_t sid;ProgramTable table;mutable std::mutex mutex;
    int priority=-1,waitSeconds=-1; // immutable after construction by StreamCam
    Bytes selected;ScramblingSample sample;unsigned clearRun=0;
    std::atomic<bool> stop{false},failed{false},forward{false},detached{false};
    std::string status="waiting_pmt",error;
    Json::Value information=camInformation(session::Info{},false,0,false);
    std::function<void(const std::string&)> onFailure;
    std::uint64_t attachedAt=0,selectionAt=0,missingSince=0;
    std::uint64_t recoveryAttempts=0, scramblingRelapses=0;
    CamOutage outage; // client mutex
    CamWaitDeadline sharedPmtDeadline; // worker thread only
    void invalidateSelection(){
        std::lock_guard<std::mutex> l(mutex);
        outage.begin(forwarding(),ciNow());
        forward=false;selected.clear();sample=ScramblingSample{};clearRun=0;selectionAt=0;
        table=ProgramTable(sid);missingSince=0;
        information=camInformation(session::Info{},false,0,false);
        status="recovering_cam";++recoveryAttempts;
    }
    bool forwarding()const{return forward&&!failed&&!stop;}
    void fail(const std::string& why){
        if(failed.exchange(true))return;
        forward=false;
        {std::lock_guard<std::mutex> lock(mutex);error=why;status="error";information=camInformation(session::Info{},false,0,false);}
        if(!stop&&onFailure)try{onFailure(why);}catch(...){}
    }
};
// Admission is deterministic and independent of hardware. A CA node is bound
// to one canonical frontend/transponder and one configured capacity.
class CamAdmission {
public:
    CamAdmission(std::string tune,unsigned limit,unsigned reserve=0):tune_(std::move(tune)),limit_(limit),reserve_(std::min(reserve,limit)){}
    bool add(const std::string& tune,unsigned limit,std::uint16_t sid,std::string& e,unsigned priority=1){
        if(tune!=tune_||limit!=limit_){e="CAM transponder or service limit differs";return false;}
        if(!sid){e="CAM service invalid";return false;}
        auto it=ids_.find(sid);
        if(it!=ids_.end()){if(it->second>=32){e="CAM consumer limit reached";return false;}++it->second;return true;}
        if(ids_.size()>=limit_){e="CAM service limit reached";return false;}
        if(priority<2&&ids_.size()>=limit_-reserve_){e="CAM capacity reserved for high priority";return false;}
        ids_.emplace(sid,1);return true;
    }
    void remove(std::uint16_t sid){auto it=ids_.find(sid);if(it!=ids_.end()&&!--it->second)ids_.erase(it);}
    bool compatible(const std::string& tune,unsigned limit)const{return tune==tune_&&limit==limit_;}
    unsigned consumers(std::uint16_t sid)const{auto it=ids_.find(sid);return it==ids_.end()?0:it->second;}
    std::size_t size()const{return ids_.size();}
    unsigned reserve()const{return reserve_;}
    void clear(){ids_.clear();}
    const std::map<std::uint16_t,unsigned>& services()const{return ids_;}
private:
    std::string tune_;unsigned limit_,reserve_;std::map<std::uint16_t,unsigned> ids_;
};
// No PIN persistence or logging. A single outstanding command per slot,
// discarded on reconnect. Callers must serialize access to worker lifetime.
// Startup-only opt-in. Exact comma-separated adapter:device:slot keys;
// malformed entries never enable a different slot. No wildcard.
inline bool mmiSlotAllowed(const std::string& list,int adapter,int device,unsigned slot){
    if(adapter<0||adapter>255||device<0||device>255||slot>31||list.size()>4096)return false;
    const auto key=std::to_string(adapter)+":"+std::to_string(device)+":"+std::to_string(slot);
    std::size_t pos=0;
    while(pos<list.size()){
        auto end=list.find(',',pos);if(end==std::string::npos)end=list.size();
        if(list.compare(pos,end-pos,key)==0)return true;
        pos=end+1;
    }
    return false;
}
// A forwarded scheme alone is not evidence of TLS. For future PIN ingress,
// require an explicitly configured local proxy and a separate verified ingress.
inline bool mmiProxyPolicy(bool configured,bool loopback,bool verifiedIngress,const std::string& scheme){
    return configured&&loopback&&verifiedIngress&&scheme=="https";
}
inline bool mmiSlotConfigured(int adapter,int device,unsigned slot){
    auto& policy=CentralSlotPolicy::instance();SlotPolicy entry;
    if(!policy.valid())return false;
    if(policy.lookup(adapter,device,slot,entry))return entry.mmi;
    static const std::string configured=[](){const char* p=std::getenv("DVBSTREAMER5_MMI_SLOTS");return p?std::string(p):std::string();}();
    return mmiSlotAllowed(configured,adapter,device,slot);
}
// Startup-only per-slot reserve: exact adapter:device:slot=count, 0..16.
inline unsigned camReserveForSlot(const std::string& list,int adapter,int device,unsigned slot){
    if(adapter<0||adapter>255||device<0||device>255||slot>31||list.size()>4096)return 0;
    const auto key=std::to_string(adapter)+":"+std::to_string(device)+":"+std::to_string(slot)+"=";
    unsigned result=0;bool found=false;
    for(std::size_t pos=0;pos<list.size();){
        auto end=list.find(',',pos);if(end==std::string::npos)end=list.size();
        if(list.compare(pos,key.size(),key)==0){
            if(found||end<pos+key.size())return 0;
            found=true;auto value=list.substr(pos+key.size(),end-pos-key.size());
            if(value.empty()||value.size()>2||!std::all_of(value.begin(),value.end(),[](char c){return c>='0'&&c<='9';}))return 0;
            result=static_cast<unsigned>(std::stoul(value));if(result>16)return 0;
        }
        pos=end+1;
    }
    return result;
}
inline unsigned camConfiguredReserve(int adapter,int device,unsigned slot){
    SlotPolicy entry;if(CentralSlotPolicy::instance().lookup(adapter,device,slot,entry))return entry.reserve;
    static const std::string configured=[](){const char* p=std::getenv("DVBSTREAMER5_CAM_RESERVED_CAPACITY");return p?std::string(p):std::string();}();
    return camReserveForSlot(configured,adapter,device,slot);
}
// Advisory routing only. A matching CAID is not proof of entitlement or TS routing.
struct CamCandidate {
    int adapter=0,device=0;unsigned slot=0,limit=0,used=0,consumers=0,reserve=0;
    bool ready=false,routeAllowed=false,sameTune=false,releasing=false;
    std::vector<std::uint16_t> caids;
};
inline bool camCandidateEligible(const CamCandidate& c,const std::vector<std::uint16_t>& required,unsigned priority=1){
    if(!c.ready||!c.routeAllowed||!c.sameTune||c.releasing||!c.limit||
       c.used>c.limit||c.consumers>=32||(!c.consumers&&c.used>=c.limit)||required.empty())return false;
    if(!c.consumers&&priority<2&&c.used>=c.limit-std::min(c.reserve,c.limit))return false;
    return std::any_of(required.begin(),required.end(),[&](auto id){
        return std::find(c.caids.begin(),c.caids.end(),id)!=c.caids.end();
    });
}
inline std::vector<CamCandidate> rankCamCandidates(std::vector<CamCandidate> candidates,const std::vector<std::uint16_t>& required,unsigned priority=1){
    candidates.erase(std::remove_if(candidates.begin(),candidates.end(),[&](const auto& c){
        return !camCandidateEligible(c,required,priority);
    }),candidates.end());
    std::sort(candidates.begin(),candidates.end(),[](const auto& a,const auto& b){
        if(bool(a.consumers)!=bool(b.consumers))return bool(a.consumers);
        // Prefer lower relative occupancy; ties have deterministic physical ordering.
        const auto lhs=a.used*b.limit,rhs=b.used*a.limit;
        if(lhs!=rhs)return lhs<rhs;
        return std::tie(a.adapter,a.device,a.slot)<std::tie(b.adapter,b.device,b.slot);
    });
    return candidates;
}
inline bool camRouteAllowed(int adapter,int device,unsigned slot){
    auto& policy=CentralSlotPolicy::instance();SlotPolicy entry;
    if(!policy.valid())return false;
    if(policy.lookup(adapter,device,slot,entry))return entry.route;
    static const std::string configured=[](){const char* p=std::getenv("DVBSTREAMER5_CAM_ROUTING_SLOTS");return p?std::string(p):std::string();}();
    return mmiSlotAllowed(configured,adapter,device,slot);
}
// Opt-in waiting on the already selected physical slot; never preempt live services.
inline bool camAutoAssignmentEnabled(){
    static const bool enabled=[](){const char* p=std::getenv("DVBSTREAMER5_CAM_AUTO_ASSIGN");return p&&std::string(p)=="1";}();
    return enabled;
}
inline bool camWaitEnabled(){
    static const bool enabled=[](){const char* p=std::getenv("DVBSTREAMER5_CAM_WAIT_QUEUE");return p&&std::string(p)=="1";}();
    return enabled;
}
inline bool camSidInList(const std::string& list,std::uint16_t sid){
    if(!sid||list.size()>4096)return false;
    const auto key=std::to_string(sid);std::size_t pos=0;
    while(pos<list.size()){
        auto end=list.find(',',pos);if(end==std::string::npos)end=list.size();
        if(list.compare(pos,end-pos,key)==0)return true;
        pos=end+1;
    }
    return false;
}
inline unsigned camSidPriority(std::uint16_t sid){
    static const std::string high=[](){const char* p=std::getenv("DVBSTREAMER5_CAM_HIGH_PRIORITY_SIDS");return p?std::string(p):std::string();}();
    static const std::string low=[](){const char* p=std::getenv("DVBSTREAMER5_CAM_LOW_PRIORITY_SIDS");return p?std::string(p):std::string();}();
    return camSidInList(high,sid)?2:camSidInList(low,sid)?0:1;
}
inline unsigned camClientPriority(const CamClient& c){return c.priority<0?camSidPriority(c.sid):static_cast<unsigned>(c.priority);}
struct CamWaitEntry {
    std::shared_ptr<CamClient> client;unsigned priority=1;std::uint64_t since=0;
    std::uint64_t timeoutMs=30000;
    bool expired(std::uint64_t now)const{return now>=since&&now-since>=timeoutMs;}
    unsigned effective(std::uint64_t now)const{
        return std::min(2U,priority+static_cast<unsigned>(std::min<std::uint64_t>(2,now>=since?(now-since)/10000:0)));
    }
};
inline bool camWaitBefore(const CamWaitEntry& a,const CamWaitEntry& b,const CamAdmission& admission,std::uint64_t now){
    const bool ar=admission.consumers(a.client->sid)>0,br=admission.consumers(b.client->sid)>0;
    if(ar!=br)return ar;
    if(a.effective(now)!=b.effective(now))return a.effective(now)>b.effective(now);
    return a.since<b.since;
}
struct MmiCommand {
    ServiceController::MmiAction action=ServiceController::MmiAction::Enter;
    unsigned choice=0;Bytes answer;
    std::uint64_t revision=0,id=0,expires=0;
};
// A dialog is closed after 60 seconds without an accepted local MMI action.
// Polling HTTP status does not renew the timer.
class MmiIdleTimer {
public:
    void observe(bool active,std::uint64_t now){
        if(!active){active_=false;since_=0;return;}
        if(!active_){active_=true;since_=now;}
    }
    void activity(std::uint64_t now){if(active_)since_=now;}
    bool expired(std::uint64_t now)const{return active_&&now>=since_&&now-since_>=60000;}
private:
    bool active_=false;std::uint64_t since_=0;
};
class MmiMailbox {
public:
    bool put(MmiCommand cmd,std::uint64_t* accepted=nullptr){
        std::lock_guard<std::mutex> l(mutex_);
        if(!enabled_||pending_||inFlight_||cmd.answer.size()>255||cmd.revision!=revision_||ciNow()<nextAllowed_)return false;
        cmd.id=nextId();cmd.expires=ciNow()+5000;nextAllowed_=ciNow()+500;
        command_=std::move(cmd);pending_=true;lastId_=command_.id;result_="queued";if(accepted)*accepted=lastId_;return true;
    }
    bool take(MmiCommand& cmd){
        std::lock_guard<std::mutex> l(mutex_);
        if(!enabled_||!pending_)return false;
        if(command_.revision!=revision_||ciNow()>=command_.expires){discard("expired_or_stale");return false;}
        cmd=std::move(command_);command_=MmiCommand{};pending_=false;inFlight_=true;return true;
    }
    void complete(std::uint64_t id,bool ok){
        std::lock_guard<std::mutex> l(mutex_);
        if(inFlight_&&lastId_==id){inFlight_=false;result_=ok?"queued_to_transport":"rejected";revision_=nextId();}
    }
    void enable(bool value){
        std::lock_guard<std::mutex> l(mutex_);
        if(enabled_!=value){nextAllowed_=0;revision_=nextId();state_=Json::Value();discard("session_changed");inFlight_=false;}
        enabled_=value;
    }
    void expirePending(std::uint64_t now){
        std::lock_guard<std::mutex> l(mutex_);
        if(pending_&&now>=command_.expires)discard("expired_or_stale");
    }
    void publish(const Json::Value& state){
        std::lock_guard<std::mutex> l(mutex_);
        if(!enabled_)return;
        if(state_!=state){state_=state;revision_=nextId();if(pending_)discard("state_changed");}
    }
    Json::Value status()const{
        std::lock_guard<std::mutex> l(mutex_);
        Json::Value v(Json::objectValue);v["ready"]=enabled_;v["revision"]=std::to_string(revision_);
        v["state"]=state_;v["request_id"]=std::to_string(lastId_);v["request_result"]=result_;return v;
    }
private:
    static std::uint64_t nextId(){static std::atomic<std::uint64_t> n{0};return ++n;}
    void discard(const char* why){command_=MmiCommand{};pending_=false;result_=why;}
    mutable std::mutex mutex_;bool enabled_=false,pending_=false,inFlight_=false;MmiCommand command_;
    std::uint64_t revision_=0,lastId_=0,nextAllowed_=0;Json::Value state_;std::string result_="idle";
};
inline Json::Value mmiPublicState(const ServiceController& cam){
    Json::Value v(Json::objectValue);const auto& p=cam.mmiPrompt();const auto& m=cam.mmiMenu();
    v["prompt_pending"]=p.pending;v["blind"]=p.blind;v["answer_length"]=static_cast<unsigned>(p.length);
    // This state is exposed only through the dedicated admin MMI endpoint.
    auto hex=[](const Bytes& bytes){std::string s;const char* d="0123456789ABCDEF";for(auto b:bytes){s+=d[b>>4];s+=d[b&15];}return s;};
    v["prompt_hex"]=hex(p.text);v["title_hex"]=hex(m.title);v["subtitle_hex"]=hex(m.subtitle);v["bottom_hex"]=hex(m.bottom);
    v["choices_hex"]=Json::Value(Json::arrayValue);for(const auto& item:m.choices)v["choices_hex"].append(hex(item));
    v["menu_pending"]=m.pending;v["list"]=m.list;v["choice_count"]=static_cast<unsigned>(m.choices.size());
    return v;
}
// Retry budget is per worker. Only sustained ready time renews the budget.
class CamRecoveryBudget {
public:
    bool begin(std::uint64_t now){
        ready_=false;stableSince_=0;
        if(cycles_>=3)return false;
        ++cycles_;return true;
    }
    void observe(bool ready,std::uint64_t now){
        if(!ready){ready_=false;stableSince_=0;return;}
        if(!ready_){ready_=true;stableSince_=now;}
        if(now>=stableSince_&&now-stableSince_>=60000)cycles_=0;
    }
    unsigned cycles()const{return cycles_;}
    static unsigned delayMs(unsigned failures){return 500U<<std::min(failures,3U);}
private:
    unsigned cycles_=0;bool ready_=false;std::uint64_t stableSince_=0;
};
class CamDeviceWorker {
public:
    CamDeviceWorker(int adapter,int device,std::string tune,unsigned limit,unsigned slot,bool enableMmi=false):
        adapter_(adapter),device_(device),limit_(limit),slot_(slot),tune_(tune),admission_(std::move(tune),limit,camConfiguredReserve(adapter,device,slot)),mmiEnabled_(enableMmi){}
    ~CamDeviceWorker(){shutdown_=true;if(thread_.joinable())thread_.join();}
    bool finished()const{return finished_.load();}
    bool prepareMenu(){
        std::lock_guard<std::mutex> lock(mutex_);
        if(!mmiEnabled_||dead_||shutdown_)return false;
        menuUntil_=ciNow()+90000;
        if(!startLocked()){menuUntil_=0;return false;}
        return true;
    }
    bool attach(const std::shared_ptr<CamClient>& c,const std::string& tune,unsigned limit,std::string& e,const std::vector<std::uint16_t>* automaticCaids=nullptr){
        std::lock_guard<std::mutex> l(mutex_);
        if(dead_||shutdown_){e="CAM worker failed or closing";return false;}
        if(c->stop||c->failed||c->detached){e="CAM consumer no longer active";return false;}
        const auto range=clients_.equal_range(c->sid);
        if(std::any_of(range.first,range.second,[&](const auto& item){return item.second==c;})||std::any_of(waiting_.begin(),waiting_.end(),[&](const auto& item){return item.client==c;})){e="CAM consumer already attached";return false;}
        if(!automaticCaids&&c->sid&&limit>=1&&limit<=16&&idleLocked()){
            auto claim=CamTuneClaim::acquire(adapter_,device_,tune);
            if(!claim){e="Another CI slot is using a different transponder";return false;}
            tune_=tune;
            limit_=limit;
            admission_=CamAdmission(tune,limit,camConfiguredReserve(adapter_,device_,slot_));
            transportClaim_=std::move(claim);
        }
        if(!c->sid||!transportClaim_||!admission_.compatible(tune,limit)){e="CAM transponder, service limit or SID invalid";return false;}
        const bool releasing=releasing_.count(c->sid)!=0;
        const bool protectedCapacity=admission_.reserve()>0&&admission_.size()>=limit_-admission_.reserve();
        // A high-priority request may use reserved capacity if no earlier
        // live high-priority request can use it. Ordinary waiting requests
        // must not prevent use of the capacity they cannot claim.
        const bool waitTurn=!admission_.consumers(c->sid)&&std::any_of(waiting_.begin(),waiting_.end(),[&](const auto& item){
            return !item.client->stop&&!item.client->failed&&!item.expired(ciNow())&&
                (!protectedCapacity||camClientPriority(*c)<2||item.priority==2);
        });
        if(automaticCaids){
            CamCandidate candidate;candidate.limit=limit_;candidate.used=static_cast<unsigned>(admission_.size());
            candidate.consumers=admission_.consumers(c->sid);candidate.ready=allocationReady_;
            candidate.routeAllowed=camRouteAllowed(adapter_,device_,slot_);candidate.sameTune=tune==tune_;
            candidate.releasing=releasing;candidate.caids=allocationCaids_;candidate.reserve=admission_.reserve();
            if(waitTurn||!camCandidateEligible(candidate,*automaticCaids,camClientPriority(*c))){e="CAM automatic admission changed";return false;}
        }
        if(releasing||waitTurn||!admission_.add(tune,limit,c->sid,e,camClientPriority(*c))){
            lastAdmissionError_=releasing?"CAM service release pending":waitTurn?"CAM requests waiting":e;
            if(automaticCaids){e="CAM automatic admission unavailable";return false;}
            const auto wait=c->waitSeconds<0?(camWaitEnabled()?30:0):c->waitSeconds;
            if(!wait||!thread_.joinable()||waiting_.size()>=64){
                if(idleLocked())transportClaim_.reset();
                if(releasing)e="CAM service release pending";
                else if(waitTurn)e="CAM requests waiting";
                return false;
            }
            {std::lock_guard<std::mutex> state(c->mutex);c->status="waiting_cam_capacity";}
            waiting_.push_back({c,camClientPriority(*c),ciNow(),static_cast<std::uint64_t>(wait)*1000});
            e.clear();return true;
        }
        lastAdmissionError_.clear();c->attachedAt=ciNow();clients_.emplace(c->sid,c);
        if(!startLocked()){eraseClientLocked(c);e="Unable to start CAM worker";return false;}
        return true;
    }
    void detach(const std::shared_ptr<CamClient>& c)noexcept{
        c->stop=true;c->forward=false;
        std::unique_lock<std::mutex> l(mutex_);
        for(auto it=waiting_.begin();it!=waiting_.end();++it)if(it->client==c){
            waiting_.erase(it);c->detached=true;return;
        }
        // Device operations run outside mutex. A faulty blocking driver may
        // delay shutdown; never release tuner ownership before CA release.
        condition_.wait(l,[&]{return c->detached.load()||dead_.load();});
    }
    Json::Value mmiStatus()const{
        Json::Value v(Json::objectValue);
        v["enabled"]=mmiEnabled_;v["worker_active"]=!dead_&&!shutdown_;
        {std::lock_guard<std::mutex> l(mutex_);v["active_clients"]=static_cast<unsigned>(clients_.size());v["reserved_services"]=static_cast<unsigned>(admission_.size());v["service_limit"]=limit_;v["priority_reserve"]=admission_.reserve();v["route_allowed"]=camRouteAllowed(adapter_,device_,slot_);v["ready"]=allocationReady_&&!dead_&&!shutdown_;
         v["mode"]=dead_||shutdown_?"idle":idleLocked()?"mmi_only":"streaming";
         v["cam_information"]=camInformation(auditInfo_,allocationReady_,static_cast<unsigned>(admission_.size()),false);
         v["last_admission_error"]=lastAdmissionError_;v["recovery_state"]=recoveryState_;v["last_link_failure"]=lastLinkFailure_;v["last_link_error"]=lastLinkError_;v["recovery_cycles"]=recoveryCycles_;v["reconnect_attempts"]=Json::UInt64(reconnectAttempts_);v["link_outage"]=linkOutage_.snapshot(ciNow());v["services"]=Json::Value(Json::arrayValue);
         for(const auto& item:admission_.services()){Json::Value service(Json::objectValue);service["sid"]=item.first;service["consumers"]=item.second;v["services"].append(service);}
         v["waiting_clients"]=static_cast<unsigned>(waiting_.size());v["wait_queue"]=Json::Value(Json::arrayValue);for(const auto& item:waiting_){Json::Value q(Json::objectValue);q["sid"]=item.client->sid;q["priority"]=item.priority;q["effective_priority"]=item.effective(ciNow());q["timeout_ms"]=Json::UInt64(item.timeoutMs);const auto now=ciNow();const auto elapsed=now>=item.since?now-item.since:0;q["remaining_ms"]=Json::UInt64(elapsed>=item.timeoutMs?0:item.timeoutMs-elapsed);v["wait_queue"].append(q);}}v["mmi"]=mailbox_.status();
        return v;
    }
    Json::Value capabilityAudit()const{
        std::lock_guard<std::mutex> l(mutex_);
        auto v=auditCamProfile(auditInfo_,allocationReady_&&!dead_&&!shutdown_,mmiEnabled_);
        v["adapter"]=adapter_;v["device"]=device_;v["slot"]=slot_;v["worker_state"]=recoveryState_;
        v["auto_route_admin_allowed"]=camRouteAllowed(adapter_,device_,slot_);
        v["routing_verified"]=false;v["last_link_failure"]=lastLinkFailure_;
        return v;
    }
    Json::Value monitoringStatus()const{
        std::lock_guard<std::mutex> l(mutex_);
        Json::Value v(Json::objectValue);v["adapter"]=adapter_;v["device"]=device_;v["slot"]=slot_;
        v["state"]=recoveryState_;v["ready"]=allocationReady_&&!dead_&&!shutdown_;
        v["used"]=static_cast<unsigned>(admission_.size());v["limit"]=limit_;v["reserve"]=admission_.reserve();
        v["waiting"]=static_cast<unsigned>(waiting_.size());v["history"]=history_.snapshot();
        v["link_outage"]=linkOutage_.snapshot(ciNow());v["consumers"]=Json::Value(Json::arrayValue);
        for(const auto& item:clients_){
            const auto& c=item.second;std::lock_guard<std::mutex> state(c->mutex);
            Json::Value row(Json::objectValue);row["sid"]=c->sid;row["status"]=c->status;row["forwarding"]=c->forwarding();
            row["clear_packets"]=Json::UInt64(c->sample.clear);row["scrambled_packets"]=Json::UInt64(c->sample.scrambled);
            row["recovery_outage"]=c->outage.snapshot(ciNow());v["consumers"].append(row);
        }
        return v;
    }
    CamCandidate candidate(const std::string& tune,std::uint16_t sid)const{
        std::lock_guard<std::mutex> l(mutex_);
        CamCandidate c;c.adapter=adapter_;c.device=device_;c.slot=slot_;c.limit=limit_;
        c.used=static_cast<unsigned>(admission_.size());c.consumers=admission_.consumers(sid);
        c.ready=allocationReady_&&!dead_&&!shutdown_;c.routeAllowed=camRouteAllowed(adapter_,device_,slot_);
        c.sameTune=transportClaim_&&tune==tune_;c.releasing=releasing_.count(sid)!=0;c.caids=allocationCaids_;c.reserve=admission_.reserve();return c;
    }
    unsigned limit()const{std::lock_guard<std::mutex> l(mutex_);return limit_;}
    bool mmiEnabled()const{return mmiEnabled_;}
    bool submitMmi(MmiCommand cmd,std::uint64_t* accepted=nullptr){
        std::lock_guard<std::mutex> lock(mutex_);
        const bool closing=cmd.action==ServiceController::MmiAction::Close;
        if(dead_||shutdown_||!mailbox_.put(std::move(cmd),accepted))return false;
        menuUntil_=ciNow()+(closing?7000:90000);
        return true;
    }
    std::size_t count()const{std::lock_guard<std::mutex> l(mutex_);return clients_.size();}
private:
    int adapter_,device_;unsigned limit_,slot_;std::string tune_;CamAdmission admission_;
    const bool mmiEnabled_;MmiMailbox mailbox_;
    CamTuneClaim::Handle transportClaim_;
    std::uint64_t menuUntil_=0; // mutex_, status polls never renew this
    std::atomic<bool> finished_{false};
    bool idleLocked()const{
        return clients_.empty()&&waiting_.empty()&&releasing_.empty()&&!admission_.size();
    }
    bool startLocked(){
        if(thread_.joinable())return true;
        try{
            thread_=std::thread([this]{
                try{run();}
                catch(const std::exception& e){failAll(e.what());}
                catch(...){failAll("CAM worker exception");}
                {std::lock_guard<std::mutex> l(mutex_);transportClaim_.reset();}
                finished_=true;
            });
            return true;
        }catch(const std::exception&){return false;}
    }
    mutable std::mutex mutex_;std::condition_variable condition_;
    std::multimap<std::uint16_t,std::shared_ptr<CamClient>> clients_;
    std::string lastAdmissionError_; // mutex_
    CamHistory history_; // mutex_
    void sampleHistoryLocked(std::uint64_t now){history_.observe(now,allocationReady_&&!dead_&&!shutdown_,static_cast<unsigned>(admission_.size()),limit_,static_cast<unsigned>(waiting_.size()),recoveryState_,lastLinkFailure_);}
    CamOutage linkOutage_; // mutex_; controller readiness, not media continuity
    std::string recoveryState_="waiting_pmt",lastLinkFailure_="none",lastLinkError_; // mutex_
    unsigned recoveryCycles_=0;std::uint64_t reconnectAttempts_=0; // mutex_
    std::vector<CamWaitEntry> waiting_; // mutex_
    std::map<std::uint16_t,bool> releasing_; // protected by mutex_
    std::map<std::uint16_t,Bytes> selectedPrograms_; // worker thread only
    bool allocationReady_=false;std::vector<std::uint16_t> allocationCaids_; // mutex_
    session::Info auditInfo_; // mutex_; only current discovery generation
    std::atomic<bool> shutdown_{false},dead_{false};std::thread thread_;
    std::vector<std::shared_ptr<CamClient>> clients()const{
        std::lock_guard<std::mutex> l(mutex_);std::vector<std::shared_ptr<CamClient>> v;
        for(const auto& p:clients_)v.push_back(p.second);return v;
    }
    void eraseClientLocked(const std::shared_ptr<CamClient>& c){
        auto range=clients_.equal_range(c->sid);
        for(auto it=range.first;it!=range.second;++it)if(it->second==c){
            clients_.erase(it);admission_.remove(c->sid);
            if(clients_.empty()&&waiting_.empty()&&!admission_.size())transportClaim_.reset();
            break;
        }
        c->detached=true;
    }
    void remove(const std::shared_ptr<CamClient>& c){
        {std::lock_guard<std::mutex> l(mutex_);eraseClientLocked(c);}
        condition_.notify_all();
    }
    // Serialize the last-owner release decision with new admissions.
    bool releaseNeeded(const std::shared_ptr<CamClient>& c,bool selected){
        std::lock_guard<std::mutex> l(mutex_);
        if(c->detached)return false;
        if(!selected||admission_.consumers(c->sid)>1){
            eraseClientLocked(c);
            if(!selected)releasing_.erase(c->sid);
            condition_.notify_all();return false;
        }
        releasing_[c->sid]=true;return true;
    }
    void promoteWaiting(std::uint64_t now,bool allowPromotion=true){
        std::vector<std::shared_ptr<CamClient>> expired;
        {
            std::lock_guard<std::mutex> l(mutex_);
            for(auto it=waiting_.begin();it!=waiting_.end();){
                auto c=it->client;
                if(c->stop||c->failed||it->expired(now)){
                    c->detached=true;
                    if(!c->stop&&!c->failed)expired.push_back(c);
                    it=waiting_.erase(it);
                }else ++it;
            }
            if(allowPromotion){
            std::stable_sort(waiting_.begin(),waiting_.end(),[&](const auto& a,const auto& b){return camWaitBefore(a,b,admission_,now);});
            for(auto it=waiting_.begin();it!=waiting_.end();){
                auto c=it->client;std::string error;
                if(releasing_.count(c->sid)||!admission_.add(tune_,limit_,c->sid,error,it->priority)){++it;continue;}
                c->attachedAt=now;clients_.emplace(c->sid,c);
                {std::lock_guard<std::mutex> state(c->mutex);c->status="waiting_pmt";}
                it=waiting_.erase(it);
            }
            }
        }
        condition_.notify_all();
        for(auto& c:expired)c->fail("CAM capacity wait timeout");
    }
    void failAll(const std::string& why){
        std::vector<std::shared_ptr<CamClient>> v;
        {std::lock_guard<std::mutex> l(mutex_);dead_=true;recoveryState_="failed";mailbox_.enable(false);
            for(auto& p:clients_){v.push_back(p.second);p.second->detached=true;}
            clients_.clear();admission_.clear();releasing_.clear();allocationReady_=false;allocationCaids_.clear();auditInfo_=session::Info{};for(auto& item:waiting_){item.client->detached=true;v.push_back(item.client);}waiting_.clear();sampleHistoryLocked(ciNow());}
        condition_.notify_all();
        for(auto& c:v)c->fail(why);
    }
    bool retireIfIdle(){
        std::lock_guard<std::mutex> l(mutex_);
        if(!idleLocked())return false;
        transportClaim_.reset();
        if(ciNow()<menuUntil_)return false;
        shutdown_=true;allocationReady_=false;allocationCaids_.clear();auditInfo_=session::Info{};recoveryState_="closing";sampleHistoryLocked(ciNow());return true;
    }
    static void sleep(){std::this_thread::sleep_for(std::chrono::milliseconds(20));}
    void run(){
        LinuxCiLink link;auto controller=std::make_unique<ServiceController>(static_cast<std::uint8_t>(slot_),16,mmiEnabled_);std::string e;
        // CamAdmission enforces the current per-slot limit before selection.
        // The controller can survive a new admission policy after idle.
        // Only an explicit menu lease permits startup without PMT.
        while(!shutdown_){
            {std::lock_guard<std::mutex> l(mutex_);sampleHistoryLocked(ciNow());}
            promoteWaiting(ciNow());
            bool have=false;
            for(auto& c:clients()){
                if(c->stop||c->failed){remove(c);continue;}
                bool valid=false;{std::lock_guard<std::mutex> l(c->mutex);valid=!c->table.pmt().empty();}
                have=have||valid;
                if(!valid&&ciNow()-c->attachedAt>=15000){c->fail("PMT timeout");remove(c);}
            }
            {std::lock_guard<std::mutex> l(mutex_);have=have||ciNow()<menuUntil_;}
            if(have)break;
            if(retireIfIdle())return;
            sleep();
        }
        if(shutdown_)return;
        CamRecoveryBudget budget;
        auto recordFailure=[&](){
            std::lock_guard<std::mutex> l(mutex_);
            linkOutage_.begin(allocationReady_,ciNow());
            allocationReady_=false;allocationCaids_.clear();auditInfo_=session::Info{};recoveryState_="recovering";
            lastLinkFailure_=ciLinkFailureName(link.failure());lastLinkError_=e;sampleHistoryLocked(ciNow());
        };
        auto reconnect=[&](bool recovery){
            mailbox_.enable(false);
            link.close();selectedPrograms_.clear();
            {std::lock_guard<std::mutex> l(mutex_);releasing_.clear();allocationReady_=false;allocationCaids_.clear();auditInfo_=session::Info{};recoveryState_=recovery?"recovering":"connecting";sampleHistoryLocked(ciNow());}
            const auto until=ciNow()+(recovery?60000:15000);
            auto housekeeping=[&](){
                for(auto& c:clients())if(c->stop||c->failed)remove(c);
                promoteWaiting(ciNow(),!count());
                {std::lock_guard<std::mutex> l(mutex_);sampleHistoryLocked(ciNow());}
                return !retireIfIdle();
            };
            for(unsigned attempt=0;attempt<32&&!shutdown_&&ciNow()<until;++attempt){
                if(!housekeeping())return false;
                {std::lock_guard<std::mutex> l(mutex_);++reconnectAttempts_;}
                controller=std::make_unique<ServiceController>(static_cast<std::uint8_t>(slot_),16,mmiEnabled_);
                if(link.open(adapter_,device_,e,slot_)&&controller->start(ciNow())){
                    std::lock_guard<std::mutex> l(mutex_);recoveryState_="discovering";sampleHistoryLocked(ciNow());return true;
                }
                recordFailure();link.close();
                if(link.failure()==CiLinkFailure::Unsupported)return false;
                const auto next=std::min<std::uint64_t>(until,ciNow()+CamRecoveryBudget::delayMs(attempt));
                while(!shutdown_&&ciNow()<next){
                    if(!housekeeping())return false;
                    sleep();
                }
            }
            return false;
        };
        if(!reconnect(false)){failAll(e.empty()?"CAM start failed":e);return;}
        MmiIdleTimer idle;
        while(!shutdown_){
            if(!link.pump(*controller,ciNow(),e)){
                recordFailure();mailbox_.enable(false);idle.observe(false,ciNow());
                for(auto& c:clients()){c->invalidateSelection();c->sharedPmtDeadline.expired(false,ciNow());}
                link.close();
                const bool allowed=budget.begin(ciNow());
                {std::lock_guard<std::mutex> l(mutex_);recoveryCycles_=budget.cycles();}
                if(!allowed||!reconnect(true)){failAll("CAM recovery exhausted: "+e);return;}
                continue;
            }
            auto& cam=*controller;
            const auto now=ciNow();budget.observe(cam.ready(),now);
            {std::lock_guard<std::mutex> l(mutex_);allocationReady_=cam.ready();allocationCaids_=cam.info().caids;auditInfo_=cam.info();
             if(cam.ready())linkOutage_.restored(now);
             recoveryState_=cam.ready()?"ready":"discovering";recoveryCycles_=budget.cycles();sampleHistoryLocked(now);}
            auto list=clients();
            // Releases have priority over additions/updates. No service is
            // removed from admission until its CA_PMT release is acknowledged.
            for(auto& c:list){
                if(!c->stop&&!c->failed)continue;
                const bool selected=cam.contains(c->sid);
                if(!selected)selectedPrograms_.erase(c->sid);
                if(releaseNeeded(c,selected)&&cam.canChange())cam.stopProgram(c->sid);
            }
            promoteWaiting(now,cam.ready()||!count());
            if(retireIfIdle())break;
            // Stable first live consumer is the PMT authority for each SID.
            // Other consumers may join only after their local PMT matches it.
            std::map<std::uint16_t,std::shared_ptr<CamClient>> leaders;
            std::map<std::uint16_t,bool> blocked;
            for(auto& c:list)if(!c->detached&&!c->stop&&!c->failed)leaders.emplace(c->sid,c);
            for(auto& c:list){
                if(c->detached||c->stop||c->failed)continue;
                Bytes pmt,selected;unsigned clear=0;std::uint64_t at=0;
                {std::lock_guard<std::mutex> l(c->mutex);
                    pmt=c->table.pmt();selected=c->selected;clear=c->clearRun;at=c->selectionAt;
                    c->information=camInformation(cam.info(),cam.ready(),static_cast<unsigned>(cam.programCount()),cam.contains(c->sid));
                    if(!cam.ready())c->status="discovering_cam";
                }
                if(!cam.ready()){c->missingSince=0;c->sharedPmtDeadline.expired(false,now);continue;}
                if(pmt.empty()){
                    if(!c->missingSince)c->missingSince=now;
                    if(now-c->missingSince>=15000)c->fail("PMT timeout");
                    continue;
                }
                c->missingSince=0;
                if(!cam.ready())continue;
                auto canonical=selectedPrograms_.find(c->sid);
                const bool matches=canonical!=selectedPrograms_.end()&&canonical->second==pmt&&cam.contains(c->sid);
                if(blocked.count(c->sid)||!matches){
                    const auto leader=leaders.find(c->sid);
                    if(leader==leaders.end()||leader->second!=c){
                        {std::lock_guard<std::mutex> l(c->mutex);
                         c->forward=false;c->selected.clear();c->clearRun=0;c->selectionAt=0;c->status="waiting_shared_pmt";}
                        if(c->sharedPmtDeadline.expired(true,now))c->fail("Shared CAM PMT mismatch timeout");
                        continue;
                    }
                    // Close all local gates before a shared PMT update.
                    for(auto& peer:list)if(peer->sid==c->sid){
                        std::lock_guard<std::mutex> l(peer->mutex);
                        peer->forward=false;peer->selected.clear();peer->clearRun=0;peer->selectionAt=0;
                    }
                    if(!cam.canChange()){blocked[c->sid]=true;continue;}
                    if(!(cam.contains(c->sid)?cam.update(pmt,e):cam.select(pmt,e))){blocked[c->sid]=true;c->fail(e);continue;}
                    selectedPrograms_[c->sid]=pmt;
                }
                c->sharedPmtDeadline.expired(false,now);
                if(pmt!=selected||!matches){
                    {std::lock_guard<std::mutex> l(c->mutex);c->selected=pmt;c->sample=ScramblingSample{};
                        c->clearRun=0;c->selectionAt=now;c->forward=false;c->status="waiting_clear_ts";}
                    continue;
                }
                if(at&&!c->forward&&clear>=20&&!c->stop){
                    std::lock_guard<std::mutex> l(c->mutex);
                    if(c->table.pmt()==c->selected&&c->clearRun>=20&&!c->stop&&!c->failed){c->forward=true;c->outage.restored(now);c->status="clear_ts_observed";}
                }
                if(at&&!c->forward&&now-at>=20000)c->fail("No clear selected TS payload after CAM request");
            }
            mailbox_.enable(mmiEnabled_&&cam.ready());
            if(mmiEnabled_&&cam.ready())mailbox_.publish(mmiPublicState(cam));
            mailbox_.expirePending(now);
            idle.observe(mmiEnabled_&&cam.ready()&&(cam.mmiPrompt().pending||cam.mmiMenu().pending),now);
            if(cam.canChange()){
                MmiCommand cmd;std::string ignored;
                if(idle.expired(now)){
                    // Invalidate queued commands before closing the dialog.
                    mailbox_.enable(false);
                    if(cam.mmiCommand(ServiceController::MmiAction::Close,0,{},ignored))
                        idle.observe(false,now);
                }else if(mailbox_.take(cmd)){
                    const bool ok=cam.mmiCommand(cmd.action,cmd.choice,cmd.answer,ignored);
                    mailbox_.complete(cmd.id,ok);
                    if(ok)idle.activity(now);
                }
            }
            sleep();
        }
        mailbox_.enable(false);
        // Last owner detached; close transport without resetting physical CAM.
        auto& cam=*controller;
        const auto until=ciNow()+2000;
        bool requested=false;
        while(ciNow()<until&&!cam.closed()){
            if(cam.canChange()&&cam.program())cam.stopProgram();
            if(!cam.program()&&!requested)requested=cam.requestClose();
            if(!link.pump(cam,ciNow(),e))break;
            sleep();
        }
    }
};
class StreamCam {
public:
    StreamCam(int adapter,int device,std::uint16_t sid,std::string tune={},unsigned limit=1,unsigned slot=0,
              std::string assignment="inherit",int priority=-1,int waitSeconds=-1):
        adapter_(adapter),device_(device),tune_(std::move(tune)),limit_(std::clamp(limit,1U,16U)),slot_(slot),c_(std::make_shared<CamClient>(sid)),
        assignmentMode_(assignment=="auto"||assignment=="inherit"?std::move(assignment):"manual"){
        c_->priority=std::clamp(priority,-1,2);c_->waitSeconds=std::clamp(waitSeconds,-1,120);
    }
    // Never open a device, reserve capacity or move an existing stream.
    static Json::Value recommendCam(int adapter,const std::string& tune,std::uint16_t sid,const std::vector<std::uint16_t>& caids){
        std::vector<std::shared_ptr<CamDeviceWorker>> workers;
        {std::lock_guard<std::mutex> l(registryMutex());for(const auto& item:registry())
            if(std::get<0>(item.first)==adapter)if(auto worker=item.second.lock())workers.push_back(std::move(worker));}
        std::vector<CamCandidate> candidates;
        for(const auto& worker:workers)candidates.push_back(worker->candidate(tune,sid));
        Json::Value result(Json::objectValue);result["advisory_only"]=true;result["candidates"]=Json::Value(Json::arrayValue);
        for(const auto& c:rankCamCandidates(std::move(candidates),caids)){
            Json::Value v(Json::objectValue);v["adapter"]=c.adapter;v["device"]=c.device;v["slot"]=c.slot;
            v["reserved_services"]=c.used;v["service_limit"]=c.limit;v["sid_consumers"]=c.consumers;
            v["free_services"]=c.limit-c.used;result["candidates"].append(v);
        }
        result["status"]=result["candidates"].empty()?"no_eligible_cam":"recommendation_available";
        return result;
    }
    static Json::Value compatibilityReport(){
        auto result=inventory();
        result["schema_version"]=1;result["passive_only"]=true;
        result["active_slot_profiles"]=Json::Value(Json::arrayValue);
        std::vector<std::shared_ptr<CamDeviceWorker>> workers;
        {std::lock_guard<std::mutex> l(registryMutex());for(const auto& item:registry())if(auto w=item.second.lock())workers.push_back(std::move(w));}
        for(const auto& w:workers)result["active_slot_profiles"].append(w->capabilityAudit());
        result["requirements"]=Json::Value(Json::arrayValue);
        for(const char* item:{"vendor_confirmed_hardware_and_driver","authorized_ci_plus_host_and_credentials","certified_content_protection_path","physical_interoperability_test"})result["requirements"].append(item);
        return result;
    }
    static Json::Value monitoringReport(){
        std::vector<std::shared_ptr<CamDeviceWorker>> workers;
        {std::lock_guard<std::mutex> l(registryMutex());for(const auto& item:registry())if(auto w=item.second.lock())workers.push_back(std::move(w));}
        Json::Value v(Json::objectValue);v["schema_version"]=1;v["history_scope"]="current_worker_memory";
        v["slots"]=Json::Value(Json::arrayValue);
        for(const auto& w:workers)v["slots"].append(w->monitoringStatus());
        return v;
    }
    static Json::Value allocationStatus(){
        std::vector<std::pair<std::tuple<int,int,unsigned>,std::shared_ptr<CamDeviceWorker>>> workers;
        {std::lock_guard<std::mutex> l(registryMutex());for(const auto& item:registry())if(auto w=item.second.lock())workers.emplace_back(item.first,std::move(w));}
        Json::Value result(Json::objectValue);result["active_workers"]=Json::Value(Json::arrayValue);
        for(const auto& item:workers){if(item.second->finished())continue;auto v=item.second->mmiStatus();v.removeMember("mmi");v.removeMember("cam_information");v["adapter"]=std::get<0>(item.first);v["device"]=std::get<1>(item.first);v["slot"]=std::get<2>(item.first);result["active_workers"].append(v);}
        return result;
    }
    static bool prepareMmi(int adapter,int device,unsigned slot){
        if(adapter<0||adapter>255||device<0||device>255||slot>=32||
           !mmiSlotConfigured(adapter,device,slot))return false;
        std::lock_guard<std::mutex> lock(registryMutex());
        reapMenus();
        const SlotKey key{adapter,device,slot};
        auto& entry=registry()[key];
        auto worker=entry.lock();
        if(!worker||worker->finished()){
            SlotPolicy policy;
            CentralSlotPolicy::instance().lookup(adapter,device,slot,policy);
            worker=std::make_shared<CamDeviceWorker>(adapter,device,"",policy.limit,slot,true);
            entry=worker;
        }
        if(!worker->prepareMenu())return false;
        menus()[key]=worker;
        return true;
    }
    static Json::Value remoteMmiStatus(int adapter,int device,unsigned slot){
        std::shared_ptr<CamDeviceWorker> worker;
        {std::lock_guard<std::mutex> l(registryMutex());
         auto it=registry().find({adapter,device,slot});
         if(it!=registry().end())worker=it->second.lock();}
        Json::Value v(Json::objectValue);
        if(worker)v=worker->mmiStatus();
        else{v["enabled"]=false;v["worker_active"]=false;v["active_clients"]=0;}
        v["configured"]=mmiSlotConfigured(adapter,device,slot);
        v["adapter"]=adapter;v["device"]=device;v["slot"]=slot;
        return v;
    }
    static bool remoteMmiCommand(int adapter,int device,unsigned slot,MmiCommand cmd,std::uint64_t& id){
        std::shared_ptr<CamDeviceWorker> worker;
        {std::lock_guard<std::mutex> l(registryMutex());auto it=registry().find({adapter,device,slot});
         if(it!=registry().end())worker=it->second.lock();}
        if(!worker||!mmiSlotConfigured(adapter,device,slot))return false;
        std::lock_guard<std::mutex> lock(registryMutex());
        if(!worker->submitMmi(std::move(cmd),&id))return false;
        menus()[{adapter,device,slot}]=worker;
        return true;
    }
    ~StreamCam(){stop();}
    StreamCam(const StreamCam&)=delete;StreamCam& operator=(const StreamCam&)=delete;
    bool start(std::string& error,std::function<void(const std::string&)> onFailure={}){
        if(worker_||c_->stop||slot_>=32){error="CAM already started, stopped or invalid slot";return false;}
        c_->onFailure=std::move(onFailure);
        // The shared DVB subscriber is already running. Never wait with the
        // registry or client mutex held; no hardware I/O on the subscriber.
        if(assignmentMode_=="auto"||(assignmentMode_=="inherit"&&camAutoAssignmentEnabled())){
            bool available=false;
            {std::lock_guard<std::mutex> lock(registryMutex());
             for(const auto& item:registry())if(std::get<0>(item.first)==adapter_)
                 if(auto worker=item.second.lock()){auto c=worker->candidate(tune_,c_->sid);
                     if(c.ready&&c.routeAllowed&&c.sameTune){available=true;break;}}}
            std::vector<std::uint16_t> caids;
            if(available){
                const auto until=ciNow()+2000;
                do{
                    {std::lock_guard<std::mutex> l(c_->mutex);caids=pmtCaids(c_->table.pmt());}
                    if(!caids.empty()||c_->stop||ciNow()>=until)break;
                    std::this_thread::sleep_for(std::chrono::milliseconds(20));
                }while(true);
            }
            if(c_->stop){error="CAM start cancelled";return false;}
            if(!caids.empty()){
                std::lock_guard<std::mutex> lock(registryMutex());
                std::vector<CamCandidate> candidates;
                for(const auto& item:registry())if(std::get<0>(item.first)==adapter_)
                    if(auto worker=item.second.lock())candidates.push_back(worker->candidate(tune_,c_->sid));
                for(const auto& candidate:rankCamCandidates(std::move(candidates),caids,camClientPriority(*c_))){
                    auto it=registry().find({candidate.adapter,candidate.device,candidate.slot});
                    if(it==registry().end())continue;
                    if(auto worker=it->second.lock()){
                        if(!worker->attach(c_,tune_,candidate.limit,error,&caids))continue;
                        {std::lock_guard<std::mutex> l(c_->mutex);
                         device_=candidate.device;slot_=candidate.slot;limit_=candidate.limit;
                         assignment_="automatic_active_cam";}
                        worker_=std::move(worker);error.clear();return true;
                    }
                }
            }
            {std::lock_guard<std::mutex> l(c_->mutex);assignment_=available?"manual_fallback_no_eligible_cam":"manual_fallback_no_active_cam";}
        }
        std::lock_guard<std::mutex> lock(registryMutex());
        SlotPolicy policy;
        if(CentralSlotPolicy::instance().lookup(adapter_,device_,slot_,policy)){
            std::lock_guard<std::mutex> state(c_->mutex);limit_=policy.limit;
        }
        for(auto it=registry().begin();it!=registry().end();){if(it->second.expired())it=registry().erase(it);else ++it;}
        reapMenus();
        auto& entry=registry()[{adapter_,device_,slot_}];auto worker=entry.lock();
        if(worker&&worker->finished())worker.reset();
        if(!worker){worker=std::make_shared<CamDeviceWorker>(adapter_,device_,tune_,limit_,slot_,mmiSlotConfigured(adapter_,device_,slot_));entry=worker;}
        if(!worker->attach(c_,tune_,limit_,error))return false;
        worker_=std::move(worker);return true;
    }
    void requestStop() noexcept {c_->stop=true;c_->forward=false;}
    void stop() noexcept {requestStop();if(worker_){worker_->detach(c_);worker_.reset();}}
    bool observe(const std::uint8_t* data,std::size_t size){
        if(c_->stop||c_->failed)return false;
        std::lock_guard<std::mutex> l(c_->mutex);
        if(c_->stop||c_->failed)return false;
        for(std::size_t i=0;i+188<=size;i+=188){
            c_->table.push(data+i);
            if(c_->selected.empty()||c_->table.pmt()!=c_->selected){c_->clearRun=0;c_->forward=false;continue;}
            const auto oldClear=c_->sample.clear,oldScrambled=c_->sample.scrambled;
            c_->sample.observe(data+i,188,c_->table.pids());
            if(c_->sample.scrambled!=oldScrambled){
                c_->clearRun=0;
                if(c_->forward.exchange(false)){
                    ++c_->scramblingRelapses;c_->selectionAt=ciNow();c_->status="waiting_clear_ts";
                }
            }
            else if(c_->sample.clear!=oldClear&&c_->clearRun<20)++c_->clearRun;
        }
        return !c_->failed&&!c_->stop;
    }
    bool forwarding()const{return c_->forwarding();}
    std::string error()const{std::lock_guard<std::mutex> l(c_->mutex);return c_->error;}
    Json::Value snapshot()const{
        std::lock_guard<std::mutex> l(c_->mutex);
        Json::Value v(Json::objectValue);v["status"]=c_->status;v["error"]=c_->error;
        v["clear_packets"]=Json::UInt64(c_->sample.clear);v["scrambled_packets"]=Json::UInt64(c_->sample.scrambled);
        v["recovery_outage"]=c_->outage.snapshot(ciNow());
        v["recovery_attempts"]=Json::UInt64(c_->recoveryAttempts);v["scrambling_relapses"]=Json::UInt64(c_->scramblingRelapses);
        v["adapter"]=adapter_;v["device"]=device_;v["sid"]=c_->sid;
        v["cam_information"]=c_->information;v["cam_assignment"]=assignment_;v["assignment_mode"]=assignmentMode_;v["priority"]=c_->priority;v["wait_seconds"]=c_->waitSeconds;
        v["forwarding"]=forwarding();v["service_limit"]=limit_;v["slot"]=slot_;return v;
    }
private:
    int adapter_,device_;std::string tune_;unsigned limit_,slot_;std::shared_ptr<CamClient> c_;
    std::shared_ptr<CamDeviceWorker> worker_;
    const std::string assignmentMode_;
    std::string assignment_="manual"; // protected by c_->mutex
    static std::map<SlotKey,std::shared_ptr<CamDeviceWorker>>& menus(){
        LinuxCiLink::initializeRegistry();
        static std::map<SlotKey,std::shared_ptr<CamDeviceWorker>> owners;
        return owners;
    }
    static void reapMenus(){
        auto& owners=menus();
        for(auto it=owners.begin();it!=owners.end();){
            if(it->second->finished())it=owners.erase(it);
            else ++it;
        }
    }
    using Registry=std::map<std::tuple<int,int,unsigned>,std::weak_ptr<CamDeviceWorker>>;
    static Registry& registry(){static Registry r;return r;}
    static std::mutex& registryMutex(){static std::mutex m;return m;}
};
} // namespace
