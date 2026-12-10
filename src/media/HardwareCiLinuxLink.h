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
class LinuxCiLink {
    struct DeviceLink {
        std::mutex mutex;SlotInbox inbox;std::string tune;int fd=-1;unsigned count=0;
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
    LinuxCiLink()=default;
    ~LinuxCiLink(){close();}
    LinuxCiLink(const LinuxCiLink&)=delete;
    LinuxCiLink& operator=(const LinuxCiLink&)=delete;
    bool open(int adapter,int device,std::string& error,unsigned slot=0,const std::string& tune={}){
        close();
#ifdef __linux__
        if(slot>=32){error="CI slot index out of range";return false;}
        std::lock_guard<std::mutex> guard(registryMutex());
        auto& entry=registry()[{adapter,device}];auto d=entry.lock();
        if(!d){
            const auto list=devices();
            const auto it=std::find_if(list.begin(),list.end(),[&](const Device& x){return x.adapter==adapter&&x.index==device;});
            if(it==list.end()){error="CA device not found";return false;}
            d=std::make_shared<DeviceLink>();
            d->fd=::open(it->path.c_str(),O_RDWR|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW);
            if(d->fd<0){error="CA open failed: "+std::to_string(errno);return false;}
            struct stat st{};ca_caps_t caps{};
            if(::fstat(d->fd,&st)!=0||!S_ISCHR(st.st_mode)){error="invalid CA device";return false;}
            if(::flock(d->fd,LOCK_EX|LOCK_NB)!=0){error="CA device busy or lock unsupported";return false;}
            if(::ioctl(d->fd,CA_GET_CAP,&caps)<0||!caps.slot_num||caps.slot_num>32||!(caps.slot_type&CA_CI_LINK)){
                error="CA_CI_LINK device with 1–32 slots required";return false;
            }
            d->count=caps.slot_num;d->tune=tune;entry=d;
        }
        std::lock_guard<std::mutex> l(d->mutex);
        if(d->broken||d->tune!=tune||slot>=d->count){error="CA device failed, different transponder or invalid slot";return false;}
        if(!readyLocked(*d,slot,error))return false;
        if(!d->inbox.reserve(slot)){error="CI slot busy or quarantined";return false;}
        device_=std::move(d);slot_=slot;error.clear();return true;
#else
        (void)adapter;(void)device;(void)slot;(void)tune;error="Linux CA API unavailable";return false;
#endif
    }
    bool pump(ServiceController& c,std::uint64_t now,std::string& error){
#ifdef __linux__
        auto d=device_;if(!d){error="CA device closed";c.disconnected(error);return false;}
        std::lock_guard<std::mutex> l(d->mutex);
        auto bad=[&](const std::string& why,bool physical=false){
            error=why;if(physical)d->broken=true;c.disconnected(why);return false;
        };
        if(d->broken)return bad("CA device I/O failed");
        if(d->inbox.failed(slot_))return bad("CI slot receive queue overflow or malformed frame");
        if(!checked_||now-lastCheck_>=1000){
            if(!readyLocked(*d,slot_,error))return bad(error);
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
    void close()noexcept{
        auto d=std::move(device_);
        if(d){std::lock_guard<std::mutex> l(d->mutex);d->inbox.release(slot_,clean_&&!d->broken);}
        checked_=false;clean_=false;lastCheck_=0;
    }
private:
    std::shared_ptr<DeviceLink> device_;unsigned slot_=0;
    bool checked_=false,clean_=false;std::uint64_t lastCheck_=0;
#ifdef __linux__
    static bool readyLocked(DeviceLink& d,unsigned index,std::string& error){
        ca_slot_info_t slot{};slot.num=static_cast<int>(index);
        if(::ioctl(d.fd,CA_GET_SLOT_INFO,&slot)<0||!(slot.type&CA_CI_LINK)||
           !(slot.flags&CA_CI_MODULE_PRESENT)||!(slot.flags&CA_CI_MODULE_READY)){
            error="CAM missing, not ready or unsupported";return false;
        }
        return true;
    }
#endif
};
} // namespace
