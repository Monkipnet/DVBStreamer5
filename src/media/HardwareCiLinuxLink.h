#pragma once
#include "media/HardwareCi.h"
#include "media/HardwareCiService.h"
#ifdef __linux__
#include <sys/file.h>
#endif
namespace dvbstreamer5::media::hardware_ci {
// Explicit opt-in only; not connected to web or stream startup in V682.
// One owner for the whole CA device, including all its slots. First backend
// supports a single-slot CA_CI_LINK device only: no foreign-slot reads.
class LinuxCiLink {
public:
    LinuxCiLink()=default;
    ~LinuxCiLink(){close();}
    LinuxCiLink(const LinuxCiLink&)=delete;
    LinuxCiLink& operator=(const LinuxCiLink&)=delete;
    bool open(int adapter,int device,std::string& error){
        close();
#ifdef __linux__
        const auto list=devices();
        const auto it=std::find_if(list.begin(),list.end(),[&](const Device& d){return d.adapter==adapter&&d.index==device;});
        if(it==list.end()){error="CA device not found";return false;}
        fd_=::open(it->path.c_str(),O_RDWR|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW);
        if(fd_<0){error="CA open failed: "+std::to_string(errno);return false;}
        struct stat st{};ca_caps_t caps{};
        if(::fstat(fd_,&st)!=0||!S_ISCHR(st.st_mode))return fail(error,"invalid CA device");
        if(::flock(fd_,LOCK_EX|LOCK_NB)!=0)return fail(error,"CA device already reserved or lock unsupported");
        if(::ioctl(fd_,CA_GET_CAP,&caps)<0||caps.slot_num!=1||!(caps.slot_type&CA_CI_LINK))
            return fail(error,"only single-slot CA_CI_LINK supported");
        if(!checkReady(error)){close();return false;}
        error.clear();return true;
#else
        (void)adapter;(void)device;error="Linux CA API unavailable";return false;
#endif
    }
    bool checkReady(std::string& error){
#ifdef __linux__
        ca_slot_info_t slot{};slot.num=0;
        if(fd_<0||::ioctl(fd_,CA_GET_SLOT_INFO,&slot)<0||!(slot.type&CA_CI_LINK)||
           !(slot.flags&CA_CI_MODULE_PRESENT)||!(slot.flags&CA_CI_MODULE_READY)){
            error="CAM missing, not ready or unsupported";return false;
        }
        return true;
#else
        error="Linux CA API unavailable";return false;
#endif
    }
    // Call repeatedly from a control worker with steady-clock milliseconds.
    // No sleeping here. Linux driver write can itself block: never call on
    // the media thread. No ioctl CA_RESET or automatic retries on hard error.
    bool pump(ServiceController& c,std::uint64_t now,std::string& error){
#ifdef __linux__
        if(fd_<0){error="CA device closed";c.disconnected(error);return false;}
        if(!checked_||now-lastCheck_>=1000){
            if(!checkReady(error)){c.disconnected(error);close();return false;}
            checked_=true;lastCheck_=now;
        }
        if(!c.tick(now))return fail(error,c.error());
        if(!c.pendingWrite().empty()){
            const auto& b=c.pendingWrite();
            const auto n=::write(fd_,b.data(),b.size());
            if(n<0&&(errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR))return true;
            if(n<0||static_cast<std::size_t>(n)!=b.size()){error="CA write failed or partial record";c.disconnected(error);close();return false;}
            c.written();return true;
        }
        if(c.closed())return true;
        // Kernel returns a record, not a byte stream; oversized messages
        // are rejected by the protocol parser rather than silently accepted.
        Bytes b(65538);
        const auto n=::read(fd_,b.data(),b.size());
        if(n<0&&(errno==EAGAIN||errno==EWOULDBLOCK||errno==EINTR))return true;
        if(n<=0){error="CA read failed or EOF";c.disconnected(error);close();return false;}
        b.resize(static_cast<std::size_t>(n));
        if(!c.receive(b,now))return fail(error,c.error());
        return true;
#else
        (void)c;(void)now;error="Linux CA API unavailable";return false;
#endif
    }
    void close()noexcept{
#ifdef __linux__
        if(fd_>=0)::close(fd_);
#endif
        fd_=-1;checked_=false;lastCheck_=0;
    }
private:
    int fd_=-1;bool checked_=false;std::uint64_t lastCheck_=0;
    bool fail(std::string& error,const std::string& why){error=why;close();return false;}
};
} // namespace
