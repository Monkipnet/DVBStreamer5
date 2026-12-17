#pragma once
#include "media/HardwareCi.h"
#include "media/HardwareCiService.h"
#include <array>
#include <memory>
#include <mutex>
#include <map>
#ifdef __linux__
#include <sys/file.h>
#endif
namespace dvbstreamer5::media::hardware_ci {
// All access under the physical device mutex. A failed slot is quarantined
// until the last owner closes the device, so stale replies cannot be reused.
class SlotInbox {
public:
    enum class Route {Queued,Inactive,Invalid,Overflow};
    bool reserve(unsigned slot){
        if(slot>=slots_.size()||slots_[slot].active||slots_[slot].retired)return false;
        slots_[slot].active=true;return true;
    }
    void release(unsigned slot,bool clean){
        if(slot>=slots_.size())return;
        auto& s=slots_[slot];s.active=false;s.retired=!clean;s.frames.clear();s.overflow=false;
    }
    bool failed(unsigned slot)const{return slot>=slots_.size()||slots_[slot].overflow;}
    Route route(Bytes b,unsigned count){
        if(b.size()<2||b[0]>=count||b[0]>=slots_.size())return Route::Invalid;
        auto& s=slots_[b[0]];
        if(!s.active||s.overflow)return Route::Inactive;
        if(b.size()<5||b.size()>transport::kFrame||s.frames.size()>=16){
            s.overflow=true;s.frames.clear();return Route::Overflow;
        }
        s.frames.push_back(std::move(b));return Route::Queued;
    }
    Bytes take(unsigned slot){
        if(slot>=slots_.size())return {};
        auto& q=slots_[slot].frames;if(q.empty())return {};
        auto b=std::move(q.front());q.pop_front();return b;
    }
private:
    struct Slot{bool active=false,retired=false,overflow=false;std::deque<Bytes> frames;};
    std::array<Slot,32> slots_{};
};
// One FD per physical CA node, serialized I/O and bounded per-slot queues.
// Each slot controller remains owned by its own worker. No CA_RESET.
enum class CiLinkFailure {None,DeviceUnavailable,SlotMissing,SlotNotReady,Unsupported,Quarantined,Protocol,DeviceIo};
inline const char* ciLinkFailureName(CiLinkFailure failure){
    switch(failure){
        case CiLinkFailure::DeviceUnavailable:return "device_unavailable";
        case CiLinkFailure::SlotMissing:return "module_missing";
        case CiLinkFailure::SlotNotReady:return "module_not_ready";
        case CiLinkFailure::Unsupported:return "unsupported";
        case CiLinkFailure::Quarantined:return "slot_quarantined";
        case CiLinkFailure::Protocol:return "protocol_error";
        case CiLinkFailure::DeviceIo:return "device_io_error";
        default:return "none";
    }
}
inline CiLinkFailure ciSlotFailure(bool readOk,bool link,bool present,bool ready){
    if(!readOk)return CiLinkFailure::DeviceIo;
    if(!link)return CiLinkFailure::Unsupported;
    if(!present)return CiLinkFailure::SlotMissing;
    if(!ready)return CiLinkFailure::SlotNotReady;
    return CiLinkFailure::None;
}
// One transport per CA node, including across independent CI slots.
// A menu does not consume transport capacity. A shared claim survives
// link recovery and is released only after the last service is removed.
class CamTuneClaim {
public:
    using Handle=std::shared_ptr<const std::string>;
    static Handle acquire(int adapter,int device,const std::string& tune){
        static std::mutex mutex;
        static std::map<std::pair<int,int>,std::weak_ptr<const std::string>> claims;
        std::lock_guard<std::mutex> lock(mutex);
        auto& entry=claims[{adapter,device}];
        if(auto current=entry.lock())return *current==tune?current:Handle{};
        auto next=std::make_shared<const std::string>(tune);
        entry=next;
        return next;
    }
};

class LinuxCiLink {
    struct DeviceLink {
        std::mutex mutex;SlotInbox inbox;int fd=-1;unsigned count=0;
        bool broken=false;
        ~DeviceLink(){
#ifdef __linux__
            if(fd>=0)::close(fd);
#endif
        }
    };
    using Key=std::pair<int,int>;
    static std::mutex& registryMutex(){static std::mutex m;return m;}
    static std::map<Key,std::weak_ptr<DeviceLink>>& registry(){static std::map<Key,std::weak_ptr<DeviceLink>> r;return r;}
public:
    // Construct the device registry before any persistent menu owners.
    static void initializeRegistry(){(void)registryMutex();(void)registry();}
    LinuxCiLink()=default;
    ~LinuxCiLink(){close();}
    LinuxCiLink(const LinuxCiLink&)=delete;
    LinuxCiLink& operator=(const LinuxCiLink&)=delete;
    bool open(int adapter,int device,std::string& error,unsigned slot=0,const std::string& tune={}){
        close();failure_=CiLinkFailure::None;
#ifdef __linux__
        if(slot>=32){failure_=CiLinkFailure::Unsupported;error="CI slot index out of range";return false;}
        std::lock_guard<std::mutex> guard(registryMutex());
        auto& entry=registry()[{adapter,device}];auto d=entry.lock();
        if(!d){
            const auto list=devices();
            const auto it=std::find_if(list.begin(),list.end(),[&](const Device& x){return x.adapter==adapter&&x.index==device;});
            if(it==list.end()){failure_=CiLinkFailure::DeviceUnavailable;error="CA device not found";return false;}
            d=std::make_shared<DeviceLink>();
            d->fd=::open(it->path.c_str(),O_RDWR|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW);
            if(d->fd<0){failure_=CiLinkFailure::DeviceUnavailable;error="CA open failed: "+std::to_string(errno);return false;}
            struct stat st{};ca_caps_t caps{};
            if(::fstat(d->fd,&st)!=0||!S_ISCHR(st.st_mode)){failure_=CiLinkFailure::Unsupported;error="invalid CA device";return false;}
            if(::flock(d->fd,LOCK_EX|LOCK_NB)!=0){failure_=CiLinkFailure::DeviceUnavailable;error="CA device busy or lock unsupported";return false;}
            if(::ioctl(d->fd,CA_GET_CAP,&caps)<0||!caps.slot_num||caps.slot_num>32||!(caps.slot_type&CA_CI_LINK)){
                failure_=CiLinkFailure::Unsupported;error="CA_CI_LINK device with 1–32 slots required";return false;
            }
            d->count=caps.slot_num;entry=d;
        }
        std::lock_guard<std::mutex> l(d->mutex);
        auto claim=tune.empty()?CamTuneClaim::Handle{}:CamTuneClaim::acquire(adapter,device,tune);
        if(d->broken||(!tune.empty()&&!claim)||slot>=d->count){failure_=d->broken?CiLinkFailure::DeviceIo:CiLinkFailure::Unsupported;error="CA device failed, different transponder or invalid slot";return false;}
        if(!readyLocked(*d,slot,error,failure_))return false;
        if(!d->inbox.reserve(slot)){failure_=CiLinkFailure::Quarantined;error="CI slot busy or quarantined";return false;}
        claim_=std::move(claim);device_=std::move(d);slot_=slot;error.clear();return true;
#else
        (void)adapter;(void)device;(void)slot;(void)tune;error="Linux CA API unavailable";return false;
#endif
    }
    bool pump(ServiceController& c,std::uint64_t now,std::string& error){
#ifdef __linux__
        auto d=device_;if(!d){failure_=CiLinkFailure::DeviceUnavailable;error="CA device closed";c.disconnected(error);return false;}
        std::lock_guard<std::mutex> l(d->mutex);
        auto bad=[&](const std::string& why,bool physical=false){
            error=why;failure_=physical?CiLinkFailure::DeviceIo:CiLinkFailure::Protocol;if(physical)d->broken=true;c.disconnected(why);return false;
        };
        if(d->broken)return bad("CA device I/O failed",true);
        if(d->inbox.failed(slot_))return bad("CI slot receive queue overflow or malformed frame");
        if(!checked_||now-lastCheck_>=1000){
            if(!readyLocked(*d,slot_,error,failure_)){c.disconnected(error);return false;}
            checked_=true;lastCheck_=now;
        }
        // Deliver a previously dispatched response before polling again.
        if(c.pendingWrite().empty()&&!c.closed()){
            auto b=d->inbox.take(slot_);
            if(!b.empty()&&!c.receive(b,now))return bad(c.error());
        }
        if(!c.tick(now))return bad(c.error());
        if(!c.pendingWrite().empty()){
            const auto& b=c.pendingWrite();
            if(b.size()<5||b[0]!=slot_)return bad("foreign slot write rejected");
            const auto n=::write(d->fd,b.data(),b.size());
            if(n<0&&(errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR))return true;
            if(n<0||static_cast<std::size_t>(n)!=b.size())return bad("CA write failed or partial record",true);
            c.written();
        }else if(c.closed()){clean_=true;return true;}
        // Drain at most one record per pump. A different active slot gets its
        // own bounded queue; no other controller is called under this lock.
        Bytes b(65538);const auto n=::read(d->fd,b.data(),b.size());
        if(n<0&&(errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR))return true;
        if(n<=0)return bad("CA read failed or EOF",true);
        b.resize(static_cast<std::size_t>(n));
        if(d->inbox.route(std::move(b),d->count)==SlotInbox::Route::Invalid)
            return bad("invalid CA device record",true);
        return true;
#else
        (void)c;(void)now;error="Linux CA API unavailable";return false;
#endif
    }
    CiLinkFailure failure()const{return failure_;}
    void close()noexcept{
        auto d=std::move(device_);
        if(d){std::lock_guard<std::mutex> l(d->mutex);d->inbox.release(slot_,clean_&&!d->broken);}
        claim_.reset();checked_=false;clean_=false;lastCheck_=0;
    }
private:
    CamTuneClaim::Handle claim_;
    std::shared_ptr<DeviceLink> device_;unsigned slot_=0;
    CiLinkFailure failure_=CiLinkFailure::None;
    bool checked_=false,clean_=false;std::uint64_t lastCheck_=0;
#ifdef __linux__
    static bool readyLocked(DeviceLink& d,unsigned index,std::string& error,CiLinkFailure& failure){
        ca_slot_info_t slot{};slot.num=static_cast<int>(index);
        const bool ok=::ioctl(d.fd,CA_GET_SLOT_INFO,&slot)==0;
        failure=ciSlotFailure(ok,(slot.type&CA_CI_LINK)!=0,(slot.flags&CA_CI_MODULE_PRESENT)!=0,(slot.flags&CA_CI_MODULE_READY)!=0);
        if(failure!=CiLinkFailure::None){error=ciLinkFailureName(failure);return false;}
        return true;
    }
#endif
};
} // namespace
