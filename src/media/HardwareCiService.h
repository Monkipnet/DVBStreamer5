#pragma once
#include "media/HardwareCiSession.h"
#include "media/HardwareCiCapmt.h"
#include <deque>
namespace dvbstreamer5::media::hardware_ci {
// Single-thread-owned, one program at a time. No device I/O in this class.
// Caller must drive it on a dedicated control worker, never the TS reader.
class ServiceController {
public:
    explicit ServiceController(std::uint8_t slot=0):transport_(slot){}
    const session::Info& info()const{return sessions_.info();}
    const std::string& error()const{return error_;}
    bool ready()const{return error_.empty()&&sessions_.discoveryComplete()&&transport_.state()==transport::State::Active;}
    bool closed()const{return transport_.state()==transport::State::Idle&&wire_.empty();}
    const Bytes& pendingWrite()const{return wire_;}
    void written(){wire_.clear();}
    void disconnected(const std::string& reason){fail(reason);}
    const session::CaPmtReply* reply()const{return hasReply_?&reply_:nullptr;}
    std::uint16_t program()const{return program_;}
    bool start(std::uint64_t now){
        if(started_)return false;
        started_=true;startedAt_=now;return consume(transport_.start(now),now);
    }
    bool select(const Bytes& pmt,std::string& error){
        if(!ready()||closing_||program_||!queue_.empty()){error="CAM unavailable or program already selected";return false;}
        Bytes a;if(!caPmt(pmt,3,1,a,error,&info().caids))return false;
        Bytes release;if(!caPmt(pmt,5,4,release,error,&info().caids))return false;
        const auto id=sessions_.sessionFor(session::ConditionalAccess);
        Bytes message{0x90,2};session::put16(message,id);message.insert(message.end(),a.begin(),a.end());
        release_={0x90,2};session::put16(release_,id);release_.insert(release_.end(),release.begin(),release.end());
        program_=session::get16(pmt,3);version_=pmt[5]&0x3f;caSession_=id;
        hasReply_=false;queue_.push_back(std::move(message));error.clear();return true;
    }
    bool stopProgram(){
        if(!ready()||!program_||release_.empty()||stopping_||closing_)return false;
        queue_.push_back(release_);stopping_=true;hasReply_=false;return true;
    }
    bool requestClose(){
        if(program_||stopping_||!queue_.empty()||!error_.empty())return false;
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
        if(program_&&(!ready()||sessions_.sessionFor(session::ConditionalAccess)!=caSession_))return fail("CAM CA session lost");
        if(transport_.canSend()){
            if(!queue_.empty()){
                auto p=std::move(queue_.front());queue_.pop_front();
                return consume(transport_.send(p,now),now);
            }
            if(stopping_){
                // Transport acknowledgment only; not proof CAM released service.
                stopping_=false;program_=0;caSession_=0;release_.clear();hasReply_=false;
            }
            if(closing_)return consume(transport_.close(now),now);
        }
        if(closing_&&closed())return true;
        return consume(transport_.tick(now),now);
    }
private:
    transport::Connection transport_;session::Manager sessions_;
    std::deque<Bytes> queue_;Bytes wire_,release_;std::string error_;
    std::uint64_t startedAt_=0,wireAt_=0;
    std::uint16_t program_=0,caSession_=0;std::uint8_t version_=0;
    bool started_=false,closing_=false,stopping_=false,hasReply_=false;
    session::CaPmtReply reply_;
    bool fail(const std::string& why){
        error_=why;transport_.reset();sessions_.reset();wire_.clear();queue_.clear();release_.clear();
        program_=0;caSession_=0;hasReply_=false;return false;
    }
    bool consume(transport::Result r,std::uint64_t now){
        if(!r.error.empty())return fail(r.error);
        if(r.messageReady){
            auto s=sessions_.receive(r.message);
            if(!s.error.empty())return fail(s.error);
            if(queue_.size()+s.outgoing.size()>32)return fail("CAM session queue full");
            for(auto& p:s.outgoing)queue_.push_back(std::move(p));
            for(auto& a:s.replies)
                if(program_&&!stopping_&&a.program==program_&&(a.versionCurrent&0x3f)==version_){
                    reply_=std::move(a);hasReply_=true;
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
