#pragma once
#include <jsoncpp/json/json.h>
#include <algorithm>
#include <cerrno>
#include <filesystem>
#include <string>
#include <vector>
#include <cstdint>
#ifdef __linux__
#include <fcntl.h>
#include <linux/dvb/ca.h>
#include <sys/ioctl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
namespace dvbstreamer5::media::hardware_ci {
struct Device {int adapter=0,index=0;std::string path;};
inline bool indexOf(const std::string& name,const std::string& prefix,int& value){
    if(name.compare(0,prefix.size(),prefix)!=0||name.size()<=prefix.size()||name.size()>prefix.size()+3)return false;
    unsigned n=0;
    for(std::size_t i=prefix.size();i<name.size();++i){
        if(name[i]<'0'||name[i]>'9')return false;
        n=n*10+static_cast<unsigned>(name[i]-'0');
    }
    if(n>255||name!=prefix+std::to_string(n))return false;
    value=static_cast<int>(n);return true;
}
inline std::vector<Device> devices(const std::filesystem::path& root="/dev/dvb"){
    std::vector<Device> out;
#ifdef __linux__
    std::error_code ec;
    for(std::filesystem::directory_iterator a(root,ec),end;!ec&&a!=end;a.increment(ec)){
        int adapter=0;
        if(!indexOf(a->path().filename().string(),"adapter",adapter))continue;
        std::error_code inner;
        if(!std::filesystem::is_directory(a->symlink_status(inner))||inner)continue;
        for(std::filesystem::directory_iterator c(a->path(),inner);!inner&&c!=end;c.increment(inner)){
            int index=0;
            if(!indexOf(c->path().filename().string(),"ca",index))continue;
            if(!std::filesystem::is_character_file(c->symlink_status(inner))||inner)continue;
            out.push_back({adapter,index,c->path().string()});
            if(out.size()>=256)break;
        }
        if(out.size()>=256)break;
    }
#endif
    std::sort(out.begin(),out.end(),[](const Device& a,const Device& b){
        return a.adapter<b.adapter||(a.adapter==b.adapter&&a.index<b.index);
    });
    return out;
}
inline Json::Value inventory(){
    Json::Value result(Json::objectValue);result["devices"]=Json::Value(Json::arrayValue);
    result["control_supported"]=false;result["experimental_link_control"]=true;result["ci_plus_supported"]=false;
    for(const auto& d:devices()){
        Json::Value v(Json::objectValue);v["adapter"]=d.adapter;v["device"]=d.index;v["path"]=d.path;
        v["status"]="detected";result["devices"].append(v);
    }
    return result;
}
inline Json::Value probe(int adapter,int index){
    Json::Value result(Json::objectValue);result["adapter"]=adapter;result["device"]=index;
    result["slots"]=Json::Value(Json::arrayValue);result["control_supported"]=false;
#ifdef __linux__
    const auto list=devices();const auto it=std::find_if(list.begin(),list.end(),[&](const Device& d){return d.adapter==adapter&&d.index==index;});
    if(it==list.end()){result["status"]="not_found";return result;}
    result["path"]=it->path;
    // Explicit maintenance diagnostic only. Opening CA can affect a driver
    // already used by another CI application. Never open on inventory/refresh.
    const int fd=::open(it->path.c_str(),O_RDONLY|O_NONBLOCK|O_CLOEXEC|O_NOFOLLOW);
    if(fd<0){result["status"]="open_failed";result["errno"]=errno;return result;}
    struct Guard{int fd;~Guard(){::close(fd);}} guard{fd};
    if(::flock(fd,LOCK_EX|LOCK_NB)!=0){result["status"]="busy_or_lock_unsupported";result["errno"]=errno;return result;}
    struct stat st{};
    if(::fstat(fd,&st)!=0||!S_ISCHR(st.st_mode)){result["status"]="invalid_device";return result;}
    ca_caps_t caps{};
    if(::ioctl(fd,CA_GET_CAP,&caps)<0){result["status"]="capability_failed";result["errno"]=errno;return result;}
    result["status"]="ok";result["slot_count"]=caps.slot_num;result["slot_type_mask"]=caps.slot_type;
    result["ci_high_level"]=(caps.slot_type&CA_CI)!=0;
    result["ci_link_level"]=(caps.slot_type&CA_CI_LINK)!=0;
    result["ci_physical_level"]=(caps.slot_type&CA_CI_PHYS)!=0;
    result["descrambler_count"]=caps.descr_num;
    for(unsigned i=0;i<std::min(caps.slot_num,32U);++i){
        ca_slot_info_t slot{};slot.num=static_cast<int>(i);
        Json::Value v(Json::objectValue);v["slot"]=i;
        if(::ioctl(fd,CA_GET_SLOT_INFO,&slot)<0){v["status"]="query_failed";v["errno"]=errno;}
        else{v["status"]="ok";v["type_mask"]=slot.type;v["present"]=(slot.flags&CA_CI_MODULE_PRESENT)!=0;v["ready"]=(slot.flags&CA_CI_MODULE_READY)!=0;}
        result["slots"].append(v);
    }
#else
    result["status"]="unsupported_platform";
#endif
    return result;
}
} // namespace
