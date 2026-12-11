#pragma once
#include "media/HardwareCiSession.h"
#include "media/HardwareCiCapmt.h"
#include <deque>
#include <map>
namespace dvbstreamer5::media::hardware_ci {
// One control-thread-owned session and one serial CA_PMT list per CAM.
class ServiceController {
public:
    explicit ServiceController(std::uint8_t slot=0,unsigned limit=1,bool enableMmi=false):transport_(slot),sessions_(enableMmi),limit_(std::clamp(limit,1U,16U)){}
    enum class MmiAction {Enter,Choose,Answer,Cancel,Close};
    const session::MmiPrompt& mmiPrompt()const{return sessions_.prompt();}
    const session::MmiMenu& mmiMenu()const{return sessions_.menu();}
    // Worker thread only; serialize with CA_PMT and transport writes.
    bool mmiCommand(MmiAction action,unsigned choice,const Bytes& answer,std::string& error){
        if(!canChange()){error="CAM busy";return false;}
        session::Result r;
        switch(action){
        case MmiAction::Enter:r=sessions_.enterMenu();break;
        case MmiAction::Choose:r=sessions_.chooseMenu(choice);break;
        case MmiAction::Answer:r=sessions_.answerMmi(answer);break;
        case MmiAction::Cancel:r=sessions_.answerMmi({},true);break;
        case MmiAction::Close:r=sessions_.closeMmi();break;
        }
        if(!r.error.empty()){error=r.error;return false;}
        for(auto& p:r.outgoing)queue_.push_back(std::move(p));
        error.clear();return true;
    }
    const session::Info& info()const{return sessions_.info();}
    const std::string& error()const{return error_;}
    bool ready()const{return error_.empty()&&sessions_.discoveryComplete()&&transport_.state()==transport::State::Active;}
    bool closed()const{return transport_.state()==transport::State::Idle&&wire_.empty();}
    const Bytes& pendingWrite()const{return wire_;}
    void written(){wire_.clear();}
    void disconnected(const std::string& reason){fail(reason);}
    std::uint16_t program()const{return programs_.empty()?0:programs_.begin()->first;}
    std::size_t programCount()const{return programs_.size();}
    bool contains(std::uint16_t sid)const{return programs_.count(sid)!=0;}
    bool canChange()const{return ready()&&!closing_&&!stopping_&&queue_.empty()&&wire_.empty()&&transport_.canSend();}
    const session::CaPmtReply* reply()const{return reply(program());}
    const session::CaPmtReply* reply(std::uint16_t sid)const{
        const auto it=programs_.find(sid);
        return it!=programs_.end()&&it->second.hasReply?&it->second.reply:nullptr;
    }
    bool start(std::uint64_t now){
        if(started_)return false;
        started_=true;startedAt_=now;return consume(transport_.start(now),now);
    }
    bool select(const Bytes& pmt,std::string& error){return change(pmt,false,error);}
    bool update(const Bytes& pmt,std::string& error){return change(pmt,true,error);}
    bool stopProgram(){return stopProgram(program());}
    bool stopProgram(std::uint16_t sid){
        if(!canChange())return false;
        auto it=programs_.find(sid);
        if(it==programs_.end())return false;
        queue_.push_back(it->second.release);stopping_=sid;it->second.hasReply=false;return true;
    }
    bool requestClose(){
        if(!programs_.empty()||stopping_||!queue_.empty()||!error_.empty())return false;
        closing_=true;return true;
    }
    bool receive(const Bytes& record,std::uint64_t now){
        if(!error_.empty()||!wire_.empty())return fail("unexpected input while output pending");
        return consume(transport_.receive(record,now),now);
    }
    bool tick(std::uint64_t now){
        if(!error_.empty())return false;
        if(!started_)return fail("controller not started");
        if(!ready()&&!closing_&&now>=startedAt_&&now-startedAt_>=30000)return fail("CAM discovery timeout");
        if(!wire_.empty()){
            if(now>=wireAt_&&now-wireAt_>=5000)return fail("CAM write timeout");
            return true;
        }
        if(!programs_.empty()&&(!ready()||sessions_.sessionFor(session::ConditionalAccess)!=caSession_))return fail("CAM CA session lost");
        if(transport_.canSend()){
            if(!queue_.empty()){
                auto p=std::move(queue_.front());queue_.pop_front();
                return consume(transport_.send(p,now),now);
            }
            if(stopping_){
                programs_.erase(stopping_);stopping_=0;
                if(programs_.empty())caSession_=0;
            }
            if(closing_)return consume(transport_.close(now),now);
        }
        if(closing_&&closed())return true;
        return consume(transport_.tick(now),now);
    }
private:
    struct Program {Bytes release;std::uint8_t version=0;bool hasReply=false;session::CaPmtReply reply;};
    transport::Connection transport_;session::Manager sessions_;unsigned limit_;
    std::map<std::uint16_t,Program> programs_;
    std::deque<Bytes> queue_;Bytes wire_;std::string error_;
    std::uint64_t startedAt_=0,wireAt_=0;
    std::uint16_t stopping_=0,caSession_=0;
    bool started_=false,closing_=false;
    bool change(const Bytes& pmt,bool updating,std::string& error){
        if(!canChange()||pmt.size()<8){error="CAM busy or invalid PMT";return false;}
        const auto sid=session::get16(pmt,3);
        if(updating!=contains(sid)||(!updating&&programs_.size()>=limit_)){
            error="CAM program duplicate, absent or limit reached";return false;
        }
        Bytes a,release;
        const auto management=updating?5:programs_.empty()?3:4;
        if(!caPmt(pmt,management,1,a,error,&info().caids)||!caPmt(pmt,5,4,release,error,&info().caids))return false;
        const auto id=sessions_.sessionFor(session::ConditionalAccess);
        auto wrap=[&](const Bytes& data){Bytes m{0x90,2};session::put16(m,id);m.insert(m.end(),data.begin(),data.end());return m;};
        Program p;p.release=wrap(release);p.version=pmt[5]&0x3f;
        programs_[sid]=std::move(p);caSession_=id;
        queue_.push_back(wrap(a));error.clear();return true;
    }
    bool fail(const std::string& why){
        error_=why;transport_.reset();sessions_.reset();wire_.clear();queue_.clear();
        programs_.clear();stopping_=0;caSession_=0;return false;
    }
    bool consume(transport::Result r,std::uint64_t now){
        if(!r.error.empty())return fail(r.error);
        if(r.messageReady){
            auto s=sessions_.receive(r.message);
            if(!s.error.empty())return fail(s.error);
            if(queue_.size()+s.outgoing.size()>32)return fail("CAM session queue full");
            for(auto& p:s.outgoing)queue_.push_back(std::move(p));
            for(auto& a:s.replies){
                auto it=programs_.find(a.program);
                if(it!=programs_.end()&&a.program!=stopping_&&(a.versionCurrent&0x3f)==it->second.version){
                    it->second.reply=std::move(a);it->second.hasReply=true;
                }
            }
        }
        if(!r.write.empty()){wire_=std::move(r.write);wireAt_=now;}
        if(transport_.state()==transport::State::Idle){
            sessions_.reset();
            if(!closing_)return fail("CAM transport deleted");
        }
        return true;
    }
};
// Count actual TS scrambling bits without altering packets. Caller supplies
// selected service's video/audio payload PIDs; PSI/null/other programs excluded.
struct ScramblingSample {
    std::uint64_t clear=0,scrambled=0,invalid=0;
    void observe(const std::uint8_t* p,std::size_t size,const std::vector<std::uint16_t>& pids){
        if(!p||size!=188||p[0]!=0x47){++invalid;return;}
        const auto pid=static_cast<std::uint16_t>(((p[1]&31)<<8)|p[2]);
        if(std::find(pids.begin(),pids.end(),pid)==pids.end())return;
        if((p[1]&0x80)||!(p[3]&0x10)||((p[3]&0x20)&&p[4]>=183)){++invalid;return;}
        const auto sc=(p[3]>>6)&3;
        if(sc==0)++clear;else if(sc>=2)++scrambled;else ++invalid;
    }
};
} // namespace
