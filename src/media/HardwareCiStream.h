#pragma once
#include "media/HardwareCiLinuxLink.h"
#include <atomic>
#include <chrono>
#include <mutex>
#include <functional>
#include <thread>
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
class StreamCam {
public:
    StreamCam(int adapter,int device,std::uint16_t sid):adapter_(adapter),device_(device),table_(sid){}
    ~StreamCam(){stop();}
    StreamCam(const StreamCam&)=delete;StreamCam& operator=(const StreamCam&)=delete;
    bool start(std::string& error,std::function<void(const std::string&)> onFailure={}){
        if(thread_.joinable()){error="CAM worker already started";return false;}
        onFailure_=std::move(onFailure);
        try{thread_=std::thread([this]{try{run();}catch(const std::exception& e){fail(e.what());}catch(...){fail("CAM worker exception");}});}
        catch(const std::exception& e){error=e.what();return false;}return true;
    }
    void requestStop() noexcept {stop_=true;forward_=false;}
    void stop() noexcept {requestStop();if(thread_.joinable())thread_.join();}
    // Subscriber thread only. Never perform CA device I/O here.
    bool observe(const std::uint8_t* data,std::size_t size){
        std::lock_guard<std::mutex> lock(mutex_);
        for(std::size_t i=0;i+188<=size;i+=188){
            table_.push(data+i);
            if(!selected_.empty()&&table_.pmt()!=selected_){
                changed_=true;forward_=false;
            }
            if(selected_.empty()||changed_)continue;
            const auto oldClear=sample_.clear,oldScrambled=sample_.scrambled;
            sample_.observe(data+i,188,table_.pids());
            if(sample_.scrambled!=oldScrambled)clearRun_=0;
            else if(sample_.clear!=oldClear&&clearRun_<20)++clearRun_;
        }
        return !failed_&&!stop_;
    }
    bool forwarding()const{return forward_&&!failed_&&!stop_;}
    std::string error()const{std::lock_guard<std::mutex> lock(mutex_);return error_;}
    Json::Value snapshot()const{
        std::lock_guard<std::mutex> lock(mutex_);
        Json::Value v(Json::objectValue);v["status"]=status_;v["error"]=error_;
        v["clear_packets"]=Json::UInt64(sample_.clear);v["scrambled_packets"]=Json::UInt64(sample_.scrambled);
        v["forwarding"]=forwarding();return v;
    }
private:
    int adapter_,device_;ProgramTable table_;mutable std::mutex mutex_;
    Bytes selected_;ScramblingSample sample_;bool changed_=false;unsigned clearRun_=0;
    std::atomic<bool> stop_{false},failed_{false},forward_{false};
    std::thread thread_;std::function<void(const std::string&)> onFailure_;std::string status_="waiting_pmt",error_;
    static std::uint64_t now(){return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());}
    static void sleep(){std::this_thread::sleep_for(std::chrono::milliseconds(20));}
    void fail(const std::string& why){{std::lock_guard<std::mutex> lock(mutex_);error_=why;status_="error";failed_=true;forward_=false;}if(!stop_&&onFailure_)try{onFailure_(why);}catch(...){}}
    void status(const std::string& s){std::lock_guard<std::mutex> lock(mutex_);status_=s;}
    void run(){
        const auto begin=now();Bytes pmt;
        while(!stop_){
            {std::lock_guard<std::mutex> lock(mutex_);pmt=table_.pmt();}
            if(!pmt.empty())break;
            if(now()-begin>=15000){fail("PMT timeout");return;}sleep();
        }
        if(stop_)return;
        LinuxCiLink link;ServiceController cam;std::string e;
        status("opening_cam");
        if(!link.open(adapter_,device_,e)||!cam.start(now())){fail(e.empty()?"CAM start failed":e);return;}
        status("discovering_cam");
        std::uint64_t selectionAt=0;
        while(!stop_){
            if(!link.pump(cam,now(),e)){fail(e);return;}
            if(!selectionAt&&cam.ready()){
                if(!cam.select(pmt,e)){fail(e);return;}
                {std::lock_guard<std::mutex> lock(mutex_);selected_=pmt;sample_=ScramblingSample{};clearRun_=0;}
                selectionAt=now();status("waiting_clear_ts");
            }
            if(selectionAt){
                bool changed,clear;
                {std::lock_guard<std::mutex> lock(mutex_);changed=changed_;clear=clearRun_>=20;}
                if(changed){fail("PMT changed; restart CI channel");break;}
                if(!forward_&&clear&&!stop_){forward_=true;status("clear_ts_observed");}
                if(!forward_&&now()-selectionAt>=20000){fail("No clear selected TS payload after CAM request");break;}
            }
            sleep();
        }
        forward_=false;
        // Best effort graceful release. No reset of physical CAM on failure.
        const auto until=now()+2000;
        if(cam.program())cam.stopProgram();
        bool requested=false;
        while(now()<until&&!cam.closed()){
            if(!cam.program()&&!requested)requested=cam.requestClose();
            if(!link.pump(cam,now(),e))break;
            sleep();
        }
        if(!failed_)status("stopped");
    }
};
} // namespace
