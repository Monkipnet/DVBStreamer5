#pragma once
#include <jsoncpp/json/json.h>
#include <map>
#include <mutex>
#include <tuple>
#include <string>

namespace dvbstreamer5::media::hardware_ci {
struct SlotPolicy {
    unsigned limit=1,reserve=0;
    bool route=false,mmi=false;
};
using SlotKey=std::tuple<int,int,unsigned>;
using SlotPolicies=std::map<SlotKey,SlotPolicy>;
inline bool parseSlotPolicies(const Json::Value& entries,SlotPolicies& out,std::string& error){
    if(!entries.isArray()||entries.size()>128){error="Expected up to 128 slot entries";return false;}
    SlotPolicies parsed;
    for(const auto& row:entries){
        if(!row.isObject()){error="Invalid slot entry";return false;}
        auto number=[&](const char* key,int min,int max){return row[key].isInt()&&row[key].asInt()>=min&&row[key].asInt()<=max;};
        if(!number("adapter",0,255)||!number("device",0,255)||!number("slot",0,31)||
           !number("limit",1,16)||!number("reserve",0,16)||row["reserve"].asInt()>row["limit"].asInt()||
           !row["route_allowed"].isBool()||!row["mmi_enabled"].isBool()||row.size()!=7){
            error="Invalid coordinates, capacity, reserve or flags";return false;
        }
        SlotKey key{row["adapter"].asInt(),row["device"].asInt(),row["slot"].asUInt()};
        SlotPolicy value{row["limit"].asUInt(),row["reserve"].asUInt(),row["route_allowed"].asBool(),row["mmi_enabled"].asBool()};
        if(!parsed.emplace(key,value).second){error="Duplicate physical slot";return false;}
    }
    out=std::move(parsed);error.clear();return true;
}
// Immutable startup policy. A saved change never mutates an active worker.
// Missing file preserves legacy environment behavior; invalid file disables
// automatic routes and MMI until an administrator repairs it.
class CentralSlotPolicy {
public:
    static CentralSlotPolicy& instance(){static CentralSlotPolicy p;return p;}
    void initialize(SlotPolicies entries,bool valid){
        std::lock_guard<std::mutex> l(mutex_);
        if(initialized_)return;
        entries_=std::move(entries);valid_=valid;initialized_=true;
    }
    bool lookup(int adapter,int device,unsigned slot,SlotPolicy& value)const{
        std::lock_guard<std::mutex> l(mutex_);
        auto it=entries_.find({adapter,device,slot});
        if(it==entries_.end())return false;
        value=it->second;return true;
    }
    bool valid()const{std::lock_guard<std::mutex> l(mutex_);return valid_;}
private:
    mutable std::mutex mutex_;SlotPolicies entries_;bool initialized_=false,valid_=true;
};
}
