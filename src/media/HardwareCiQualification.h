#pragma once
#include <jsoncpp/json/json.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
namespace dvbstreamer5::media::hardware_ci {
// Single bounded, process-local qualification session; no device operations.
class CamQualification {
    struct Track {
        std::string generation;
        std::uint64_t last=0,cc=0,payload=0,scrambled=0,observed=0,forwarded=0,
            ccDelta=0,payloadDelta=0,scrambledDelta=0,samples=0,gaps=0,restarts=0,
            minInput=0,maxInput=0,minOutput=0,maxOutput=0,zeroOutput=0;
        bool seen=false,forwarding=false;
        Json::Value latest;
    };
public:
    static CamQualification& instance(){static CamQualification q;return q;}
    static std::uint64_t clock(){return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();}
    static bool validDuration(unsigned s){return s==900||s==3600||s==10800||s==86400;}
    bool start(unsigned seconds,std::uint64_t now){
        std::lock_guard<std::mutex> l(mutex_);expire(now);
        if(active_||!validDuration(seconds))return false;
        tracks_.clear();active_=true;started_=now;ended_=0;duration_=seconds;state_="running";truncated_=false;return true;
    }
    void stop(std::uint64_t now){std::lock_guard<std::mutex> l(mutex_);expire(now);if(active_){active_=false;ended_=now;state_="stopped";}}
    bool active(std::uint64_t now){std::lock_guard<std::mutex> l(mutex_);expire(now);return active_;}
    void observe(const Json::Value& samples,std::uint64_t now){
        std::lock_guard<std::mutex> l(mutex_);expire(now);if(!active_||now<started_||!samples.isArray())return;
        for(const auto& row:samples){
            const auto id=row["stream_id"].asString();if(id.empty()||id.size()>256)continue;
            auto it=tracks_.find(id);
            if(it==tracks_.end()){if(tracks_.size()>=32){truncated_=true;continue;}it=tracks_.emplace(id,Track{}).first;}
            auto& t=it->second;
            auto gen=row["generation"].asString();auto cc=row["input_cc_errors"].asUInt64();
            auto payload=row["output_payload_packets"].asUInt64();auto scrambled=row["output_scrambled_packets"].asUInt64();
            const auto in=row["input_bps"].asUInt64(),out=row["output_payload_bps"].asUInt64();
            if(t.seen&&now<=t.last)continue;
            if(t.seen){
                if(gen!=t.generation){++t.restarts;++t.gaps;}
                else if(now-t.last>15000||cc<t.cc||payload<t.payload||scrambled<t.scrambled){++t.gaps;}
                else {t.observed+=now-t.last;if(t.forwarding)t.forwarded+=now-t.last;t.ccDelta+=cc-t.cc;t.payloadDelta+=payload-t.payload;t.scrambledDelta+=scrambled-t.scrambled;}
            }
            t.minInput=t.samples?std::min<std::uint64_t>(t.minInput,in):in;t.maxInput=std::max<std::uint64_t>(t.maxInput,in);
            t.minOutput=t.samples?std::min<std::uint64_t>(t.minOutput,out):out;t.maxOutput=std::max<std::uint64_t>(t.maxOutput,out);
            if(!out)++t.zeroOutput;++t.samples;t.last=now;t.generation=gen;t.cc=cc;t.payload=payload;t.scrambled=scrambled;
            t.forwarding=row["forwarding"].asBool();t.latest=row;t.seen=true;
        }
    }
    Json::Value report(std::uint64_t now){
        std::lock_guard<std::mutex> l(mutex_);expire(now);
        Json::Value r(Json::objectValue);r["schema_version"]=1;r["scope"]="passive_current_process";r["state"]=state_;r["active"]=active_;
        r["duration_seconds"]=duration_;r["sample_interval_seconds"]=5;r["max_streams"]=32;r["truncated"]=truncated_;
        r["elapsed_ms"]=Json::UInt64(state_=="idle"?0:(active_?now:ended_)>=started_?(active_?now:ended_)-started_:0);
        r["pcr_measurement_available"]=false;r["hardware_certification"]=false;r["streams"]=Json::Value(Json::arrayValue);
        for(const auto& item:tracks_){
            const auto& t=item.second;auto v=t.latest;v["samples"]=Json::UInt64(t.samples);v["observed_ms"]=Json::UInt64(t.observed);
            v["forwarding_observed_ms"]=Json::UInt64(t.forwarded);v["input_cc_delta"]=Json::UInt64(t.ccDelta);
            v["output_payload_delta"]=Json::UInt64(t.payloadDelta);v["output_scrambled_delta"]=Json::UInt64(t.scrambledDelta);
            v["gaps"]=Json::UInt64(t.gaps);v["restarts"]=Json::UInt64(t.restarts);
            v["input_min_bps"]=Json::UInt64(t.minInput);v["input_max_bps"]=Json::UInt64(t.maxInput);
            v["output_payload_min_bps"]=Json::UInt64(t.minOutput);v["output_payload_max_bps"]=Json::UInt64(t.maxOutput);
            v["zero_output_samples"]=Json::UInt64(t.zeroOutput);
            v["currently_observed"]=active_&&now>=t.last&&now-t.last<=15000;
            r["streams"].append(v);
        }return r;
    }
private:
    std::mutex mutex_;std::map<std::string,Track> tracks_;bool active_=false,truncated_=false;
    std::uint64_t started_=0,ended_=0;unsigned duration_=0;std::string state_="idle";
    void expire(std::uint64_t now){if(active_&&now>=started_&&now-started_>=std::uint64_t(duration_)*1000){active_=false;ended_=started_+std::uint64_t(duration_)*1000;state_="completed";}}
};
}
