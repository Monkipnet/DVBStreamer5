#pragma once
#include <jsoncpp/json/json.h>
#include <algorithm>
#include <map>
#include <set>
#include <deque>
#include <mutex>
#include <string>
#include <vector>
#include <cstdint>
#include <cstdlib>
namespace dvbstreamer5::media::hardware_ci {
// One incident per physical slot. Only previously forwarding consumers
// with an active recovery outage contribute; startup is not an incident.
class CamIncidents {
    struct Active {std::uint64_t start=0,last=0;std::set<unsigned> sids;std::map<unsigned,unsigned> affectedCounts;unsigned consumers=0;bool notified=false;};
    struct Completed {std::string slot;Active incident;std::uint64_t end;bool recovered;};
public:
    static CamIncidents& instance(){static CamIncidents value;return value;}
    static unsigned threshold(const char* p){
        if(!p||!*p)return 10;
        std::string s(p);if(s.size()>3||!std::all_of(s.begin(),s.end(),[](char c){return c>='0'&&c<='9';}))return 10;
        auto n=std::stoul(s);return n<=300?static_cast<unsigned>(n):10;
    }
    std::vector<std::string> observe(const Json::Value& report,std::uint64_t now,unsigned seconds){
        std::lock_guard<std::mutex> l(mutex_);std::vector<std::string> messages;
        if(!report["slots"].isArray())return messages;
        std::set<std::string> seen;
        for(const auto& s:report["slots"]){
            const auto key=std::to_string(s["adapter"].asInt())+":"+std::to_string(s["device"].asInt())+":"+std::to_string(s["slot"].asUInt());
            seen.insert(key);std::set<unsigned> affected;std::map<unsigned,unsigned> affectedCounts,forwarding;unsigned count=0;std::uint64_t age=0;
            for(const auto& c:s["consumers"]){
                if(c["forwarding"].asBool())++forwarding[c["sid"].asUInt()];
                if(c["recovery_outage"]["active"].asBool()){
                    affected.insert(c["sid"].asUInt());++affectedCounts[c["sid"].asUInt()];++count;age=std::max<std::uint64_t>(age,c["recovery_outage"]["current_ms"].asUInt64()/1000);
                }
            }
            auto it=active_.find(key);
            if(it!=active_.end()&&(now<it->second.last||now-it->second.last>15)){
                finish(key,it->second,it->second.last,false,messages);active_.erase(it);it=active_.end();
            }
            if(count){
                if(it==active_.end())it=active_.emplace(key,Active{now>=age?now-age:now,now,{},{},0,false}).first;
                auto& v=it->second;v.last=now;v.sids.insert(affected.begin(),affected.end());v.consumers=std::max(v.consumers,count);for(const auto& item:affectedCounts)v.affectedCounts[item.first]=std::max(v.affectedCounts[item.first],item.second);
                if(!v.notified&&now>=v.start&&now-v.start>=seconds){v.notified=true;messages.push_back(message(key,v,now,"CAM incident started"));}
            }else if(it!=active_.end()){
                const auto& v=it->second;
                // Require all previously affected SID to be present and forwarding;
                // an absent/stopped consumer is not proof of recovery.
                bool recovered=s["ready"].asBool()&&std::all_of(v.affectedCounts.begin(),v.affectedCounts.end(),[&](const auto& x){return forwarding[x.first]>=x.second;});
                finish(key,v,now,recovered,messages);active_.erase(it);
            }
        }
        for(auto it=active_.begin();it!=active_.end();){
            if(seen.count(it->first)){++it;continue;}
            finish(it->first,it->second,it->second.last,false,messages);it=active_.erase(it);
        }
        return messages;
    }
    Json::Value report()const{
        std::lock_guard<std::mutex> l(mutex_);Json::Value out(Json::objectValue);
        out["scope"]="current_process";out["active"]=Json::Value(Json::arrayValue);out["completed"]=Json::Value(Json::arrayValue);
        for(const auto& x:active_)out["active"].append(row(x.first,x.second,x.second.last,false,"active"));
        for(const auto& x:completed_)out["completed"].append(row(x.slot,x.incident,x.end,x.recovered,x.recovered?"recovered":"unobserved"));
        return out;
    }
private:
    mutable std::mutex mutex_;std::map<std::string,Active> active_;std::deque<Completed> completed_;
    static Json::Value row(const std::string& slot,const Active& v,std::uint64_t end,bool recovered,const char* status){
        Json::Value r(Json::objectValue);r["slot"]=slot;r["start_utc"]=Json::UInt64(v.start);r["end_utc"]=Json::UInt64(end);
        r["duration_s"]=Json::UInt64(end>=v.start?end-v.start:0);r["status"]=status;r["recovered"]=recovered;r["peak_consumers"]=v.consumers;
        r["sids"]=Json::Value(Json::arrayValue);for(auto sid:v.sids)r["sids"].append(sid);return r;
    }
    static std::string message(const std::string& key,const Active& v,std::uint64_t now,const char* title){
        std::string result=std::string(title)+" | CA "+key+" | "+std::to_string(now>=v.start?now-v.start:0)+" s | SID";
        unsigned n=0;for(auto id:v.sids){if(n++>=16)break;result+=" "+std::to_string(id);}return result;
    }
    void finish(const std::string& key,const Active& v,std::uint64_t end,bool recovered,std::vector<std::string>& messages){
        if(completed_.size()==256)completed_.pop_front();completed_.push_back({key,v,end,recovered});
        if(v.notified)messages.push_back(message(key,v,end,recovered?"CAM incident recovered":"CAM incident observation ended; recovery unconfirmed"));
    }
};
}
