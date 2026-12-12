#pragma once
#include <jsoncpp/json/json.h>
#include "media/HardwareCiIncidents.h"
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <vector>
#include <cstdio>
#include <map>
#include <mutex>
#include <thread>
#include <iostream>
#include <fcntl.h>
#include <unistd.h>
namespace dvbstreamer5::media::hardware_ci {
// Hourly observed-time buckets. Never attribute a process restart or a
// missing observation to a CAM outage. No disk I/O in the media workers.
class CamArchive {
public:
    static CamArchive& instance(){static CamArchive a;return a;}
    static std::uint64_t wall(){return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();}
    static unsigned retention(const char* p){
        if(!p||!*p)return 30;
        std::string s(p);if(s.size()>2||!std::all_of(s.begin(),s.end(),[](char c){return c>='0'&&c<='9';}))return 30;
        auto n=std::stoul(s);return n>=1&&n<=30?static_cast<unsigned>(n):30;
    }
    void initialize(const std::filesystem::path& directory){
        std::lock_guard<std::mutex> l(mutex_);path_=directory/"hardware-ci-history.json";days_=retention(std::getenv("DVBSTREAMER5_CAM_HISTORY_DAYS"));
        std::error_code ec;auto size=std::filesystem::file_size(path_,ec);
        if(ec){std::error_code existsError;const bool exists=std::filesystem::exists(path_,existsError);if(exists||existsError){error_="archive unreadable";loadBlocked_=true;}return;}
        if(size>maxBytes){error_="archive too large";loadBlocked_=true;return;}
        std::ifstream in(path_);Json::Value root;Json::CharReaderBuilder reader;std::string error;
        reader["rejectDupKeys"]=true;reader["failIfExtra"]=true;
        if(!in||!Json::parseFromStream(reader,in,&root,&error)||!root.isObject()||
           !root["version"].isInt()||root["version"].asInt()!=1||!root["buckets"].isArray()||!root["events"].isArray()||
           root["buckets"].size()>maxBuckets||root["events"].size()>maxEvents){error_="invalid archive";loadBlocked_=true;return;}
        for(const auto& b:root["buckets"]){
            if(!b.isObject()||!b["slot"].isString()||b["slot"].asString().size()>16||!b["hour"].isUInt64()||!b["observed_s"].isUInt64()||!b["ready_s"].isUInt64()||b["ready_s"].asUInt64()>b["observed_s"].asUInt64()||b["observed_s"].asUInt64()>3600||b["hour"].asUInt64()%3600!=0)continue;
            Json::Value clean(Json::objectValue);for(const char* k:{"slot","hour","observed_s","ready_s"})clean[k]=b[k];buckets_.append(clean);
        }
        for(const auto& e:root["events"])if(e.isObject()&&e["slot"].isString()&&e["slot"].asString().size()<=16&&e["at"].isUInt64()&&e["state"].isString()&&e["state"].asString().size()<=32){Json::Value clean(Json::objectValue);for(const char* k:{"slot","at","state","ready"})clean[k]=e[k];events_.append(clean);}
        prune(wall());
    }
    void ingest(const Json::Value& report,std::uint64_t now){
        std::lock_guard<std::mutex> l(mutex_);
        std::map<std::string,Previous> next;
        const auto& slots=report["slots"];
        if(!slots.isArray())return;
        for(const auto& s:slots){
            if(!s.isObject()||!s["adapter"].isInt()||!s["device"].isInt()||!s["slot"].isUInt()||!s["ready"].isBool()||!s["state"].isString())continue;
            const auto key=std::to_string(s["adapter"].asInt())+":"+std::to_string(s["device"].asInt())+":"+std::to_string(s["slot"].asUInt());
            Previous p{now,s["ready"].asBool(),s["state"].asString()};
            const auto old=previous_.find(key);
            if(old!=previous_.end()&&now>old->second.at&&now-old->second.at<=90){
                auto start=old->second.at;
                while(start<now){auto end=std::min(now,(start/3600+1)*3600);addBucket(key,start/3600*3600,end-start,old->second.ready);start=end;}
                if(p.state!=old->second.state||p.ready!=old->second.ready)addEvent(key,now,p.state,p.ready);
            }else addEvent(key,now,"observation_started",p.ready);
            next.emplace(key,p);
        }
        for(const auto& item:previous_)if(!next.count(item.first))addEvent(item.first,now,"unobserved",false);
        previous_=std::move(next);prune(now);
    }
    Json::Value report(unsigned hours,std::uint64_t now)const{
        std::lock_guard<std::mutex> l(mutex_);Json::Value out(Json::objectValue);
        out["version"]=1;out["retention_days"]=days_;out["window_hours"]=hours;out["storage_error"]=error_;
        out["approximate_hourly_buckets"]=true;out["buckets"]=Json::Value(Json::arrayValue);out["events"]=Json::Value(Json::arrayValue);out["summary"]=Json::Value(Json::arrayValue);
        const auto start=now>hours*3600ULL?now-hours*3600ULL:0;
        std::map<std::string,std::pair<std::uint64_t,std::uint64_t>> sums;
        for(const auto& b:buckets_){auto h=b["hour"].asUInt64();if(h+3600<=start||h>now)continue;out["buckets"].append(b);auto& sum=sums[b["slot"].asString()];sum.first+=b["observed_s"].asUInt64();sum.second+=b["ready_s"].asUInt64();}
        for(const auto& e:events_)if(e["at"].asUInt64()>=start&&e["at"].asUInt64()<=now)out["events"].append(e);
        // Only fully observed ready -> not ready -> ready transitions.
        struct Metric{bool known=false,ready=false,open=false;std::uint64_t since=0,total=0,count=0;};
        std::map<std::string,Metric> metrics;
        for(const auto& e:out["events"]){
            auto& m=metrics[e["slot"].asString()];auto state=e["state"].asString();auto at=e["at"].asUInt64();
            if(state=="unobserved"||!e["ready"].isBool()){m.known=false;m.open=false;continue;}
            if(state=="observation_started"){m.known=true;m.ready=e["ready"].asBool();m.open=false;continue;}
            bool ready=e["ready"].asBool();
            if(m.known&&m.ready&&!ready){m.open=true;m.since=at;}
            if(m.open&&ready){if(at>=m.since){m.total+=at-m.since;++m.count;}m.open=false;}
            m.known=true;m.ready=ready;
        }
        for(const auto& item:sums){Json::Value s(Json::objectValue);s["slot"]=item.first;s["observed_s"]=Json::UInt64(item.second.first);s["ready_s"]=Json::UInt64(item.second.second);s["readiness_percent"]=item.second.first?100.0*item.second.second/item.second.first:0.0;const auto& m=metrics[item.first];s["completed_observed_incidents"]=Json::UInt64(m.count);s["mttr_s"]=m.count?Json::Value(double(m.total)/m.count):Json::Value(Json::nullValue);s["observed_ready_seconds_per_completed_incident"]=m.count?Json::Value(double(item.second.second)/m.count):Json::Value(Json::nullValue);out["summary"].append(s);}
        return out;
    }
    void persist(){
        Json::Value root(Json::objectValue);std::filesystem::path path;
        {std::lock_guard<std::mutex> l(mutex_);if(path_.empty()||loadBlocked_)return;path=path_;root["version"]=1;root["buckets"]=buckets_;root["events"]=events_;}
        Json::StreamWriterBuilder writer;writer["indentation"]="";auto data=Json::writeString(writer,root);
        bool ok=false;
        if(data.size()<=maxBytes){
            auto name=path.string()+".tmp.XXXXXX";std::vector<char> temp(name.begin(),name.end());temp.push_back(0);
            int fd=::mkstemp(temp.data());
            if(fd>=0){std::size_t offset=0;while(offset<data.size()){auto n=::write(fd,data.data()+offset,data.size()-offset);if(n<=0)break;offset+=static_cast<std::size_t>(n);}
                ok=offset==data.size()&&::fsync(fd)==0; if(::close(fd)!=0)ok=false;
                if(ok)ok=::rename(temp.data(),path.c_str())==0;
                if(!ok)::unlink(temp.data());
            }
        }
        std::lock_guard<std::mutex> l(mutex_);error_=ok?"":"archive write failed or size limit exceeded";
    }
private:
    struct Previous{std::uint64_t at;bool ready;std::string state;};
    static constexpr unsigned maxBuckets=32768,maxEvents=4096,maxBytes=8*1024*1024;
    mutable std::mutex mutex_;std::filesystem::path path_;unsigned days_=30;std::string error_;bool loadBlocked_=false;
    Json::Value buckets_=Json::Value(Json::arrayValue),events_=Json::Value(Json::arrayValue);
    std::map<std::string,Previous> previous_;
    void addBucket(const std::string& key,std::uint64_t hour,std::uint64_t seconds,bool ready){
        for(auto it=buckets_.end();it!=buckets_.begin();){--it;auto& b=*it;if(b["hour"].asUInt64()==hour&&b["slot"].asString()==key){
            b["observed_s"]=Json::UInt64(b["observed_s"].asUInt64()+seconds);if(ready)b["ready_s"]=Json::UInt64(b["ready_s"].asUInt64()+seconds);return;}}
        Json::Value b(Json::objectValue);b["slot"]=key;b["hour"]=Json::UInt64(hour);b["observed_s"]=Json::UInt64(seconds);b["ready_s"]=Json::UInt64(ready?seconds:0);buckets_.append(b);
    }
    void addEvent(const std::string& key,std::uint64_t at,const std::string& state,bool ready){Json::Value e(Json::objectValue);e["slot"]=key;e["at"]=Json::UInt64(at);e["state"]=state.substr(0,32);e["ready"]=ready;events_.append(e);}
    void prune(std::uint64_t now){
        auto cutoff=now>days_*86400ULL?now-days_*86400ULL:0;
        auto trim=[&](Json::Value& list,const char* key,unsigned cap,unsigned grace){Json::Value next(Json::arrayValue);for(Json::ArrayIndex i=0;i<list.size();++i)if(i+cap>=list.size()&&list[i][key].asUInt64()+grace>=cutoff&&list[i][key].asUInt64()<=now)next.append(list[i]);list=std::move(next);};
        trim(buckets_,"hour",maxBuckets,3600);trim(events_,"at",maxEvents,0);
    }
};
// Owned by main; background thread owns disk writes and is joined on exit.
class CamArchiveCollector {
public:
    using Snapshot=std::function<Json::Value()>;
    CamArchiveCollector(const std::filesystem::path& dir,Snapshot snapshot,std::function<void(const std::string&)> alert={}){
        try{
            CamArchive::instance().initialize(dir);
            thread_=std::thread([this,snapshot=std::move(snapshot),alert=std::move(alert)]{
                std::unique_lock<std::mutex> lock(mutex_);
                auto lastWrite=std::chrono::steady_clock::time_point::min();
                const auto threshold=CamIncidents::threshold(std::getenv("DVBSTREAMER5_CAM_ALERT_SECONDS"));
                while(!stop_){
                    lock.unlock();
                    try{
                        const auto report=snapshot();const auto now=CamArchive::wall();
                        for(const auto& message:CamIncidents::instance().observe(report,now,threshold))if(alert)alert(message);
                        auto clock=std::chrono::steady_clock::now();
                        if(lastWrite==std::chrono::steady_clock::time_point::min()||clock-lastWrite>=std::chrono::seconds(60)){
                            auto& a=CamArchive::instance();a.ingest(report,now);a.persist();lastWrite=clock;
                        }
                    }catch(const std::exception& e){std::cerr<<"CAM archive: "<<e.what()<<std::endl;}catch(...){std::cerr<<"CAM archive failure"<<std::endl;}
                    lock.lock();cv_.wait_for(lock,std::chrono::seconds(5),[&]{return stop_;});
                }
            });
        }catch(const std::exception& e){std::cerr<<"CAM archive unavailable: "<<e.what()<<std::endl;}
    }
    ~CamArchiveCollector(){{std::lock_guard<std::mutex> lock(mutex_);stop_=true;}cv_.notify_all();if(thread_.joinable())thread_.join();}
private:
    std::mutex mutex_;std::condition_variable cv_;bool stop_=false;std::thread thread_;
};
}
