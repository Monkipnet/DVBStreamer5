#pragma once
#include <jsoncpp/json/json.h>
#include <cstdint>
#include <deque>
#include <string>
#include <algorithm>
namespace dvbstreamer5::media::hardware_ci {
// Caller serializes access. Time is monotonic milliseconds, not wall time.
class CamHistory {
    struct Point {std::uint64_t at;unsigned used,limit,waiting;bool ready;};
    struct Event {std::uint64_t at;std::string state,reason;};
public:
    void observe(std::uint64_t now,bool ready,unsigned used,unsigned limit,unsigned waiting,const std::string& state,const std::string& reason){
        if(seen_&&now<lastAt_)return;
        if(seen_){observed_+=now-lastAt_;if(lastReady_)readyMs_+=now-lastAt_;}
        if(!seen_||state!=state_||reason!=reason_){
            if(events_.size()==64)events_.pop_front();
            events_.push_back({now,state,reason});state_=state;reason_=reason;
        }
        if(points_.empty()||now-points_.back().at>=5000){
            if(points_.size()==120)points_.pop_front();
            points_.push_back({now,used,limit,waiting,ready});
        }
        seen_=true;lastAt_=now;lastReady_=ready;
    }
    Json::Value snapshot()const{
        Json::Value v(Json::objectValue);v["observed_ms"]=Json::UInt64(observed_);v["ready_ms"]=Json::UInt64(readyMs_);
        if(observed_)v["readiness_percent"]=100.0*static_cast<double>(readyMs_)/static_cast<double>(observed_);
        else v["readiness_percent"]=Json::nullValue;
        v["samples"]=Json::Value(Json::arrayValue);v["events"]=Json::Value(Json::arrayValue);
        for(const auto& p:points_){Json::Value x(Json::objectValue);x["at_monotonic_ms"]=Json::UInt64(p.at);x["used"]=p.used;x["limit"]=p.limit;x["waiting"]=p.waiting;x["ready"]=p.ready;v["samples"].append(x);}
        for(const auto& e:events_){Json::Value x(Json::objectValue);x["at_monotonic_ms"]=Json::UInt64(e.at);x["state"]=e.state;x["reason"]=e.reason;v["events"].append(x);}
        return v;
    }
private:
    bool seen_=false,lastReady_=false;
    std::uint64_t lastAt_=0,observed_=0,readyMs_=0;
    std::string state_,reason_;
    std::deque<Point> points_;std::deque<Event> events_;
};
}
