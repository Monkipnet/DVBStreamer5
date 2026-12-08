#pragma once
#include "media/NativeCodecRuntime.h"
#include <jsoncpp/json/json.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace dvbstreamer5::media::graphics {
struct Rect { int x=0,y=0,w=0,h=0; };
struct Image { std::vector<std::uint8_t> rgba; int ms=100; };
struct Entry {
    bool logo=false,remove=false;
    Rect logoRect,removeRect;
    int width=0,height=0,opacity=100;
    unsigned period=0;
    std::vector<Image> frames;
    std::chrono::steady_clock::time_point epoch=std::chrono::steady_clock::now();
};
inline bool integer(const Json::Value& v,int low,int high) {
    return v.isInt()&&v.asInt()>=low&&v.asInt()<=high;
}
inline bool rectangle(const Json::Value& v,Rect& r) {
    if(!v.isObject()||!integer(v["x"],0,99)||!integer(v["y"],0,99)||
       !integer(v["w"],1,50)||!integer(v["h"],1,50))return false;
    r={v["x"].asInt(),v["y"].asInt(),v["w"].asInt(),v["h"].asInt()};
    return r.x+r.w<=100&&r.y+r.h<=100;
}
// Strict bounded Base64; decode only image bytes, never run a file parser.
inline bool decode(const std::string& s,std::size_t bytes,std::vector<std::uint8_t>& out) {
    static constexpr char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    if(s.size()!=4*((bytes+2)/3))return false;
    out.clear();out.reserve(bytes);
    unsigned value=0,bits=0;
    for(std::size_t i=0;i<s.size();++i){
        const char c=s[i];
        if(c=='='){
            const auto padding=(3-bytes%3)%3;
            if(!padding||i!=s.size()-padding)return false;
            for(;i<s.size();++i)if(s[i]!='=')return false;
            break;
        }
        const auto* p=std::find(alphabet,alphabet+64,c);
        if(p==alphabet+64)return false;
        value=(value<<6)|static_cast<unsigned>(p-alphabet);bits+=6;
        if(bits>=8){bits-=8;out.push_back(static_cast<std::uint8_t>(value>>bits));}
    }
    return out.size()==bytes&&(!bits||(value&((1U<<bits)-1U))==0);
}
inline bool parse(const Json::Value& v,Entry& e,std::string& error) {
    error="Invalid broadcast graphics settings";
    if(!v.isObject()||!v["stream_id"].isString()||
       v["stream_id"].asString().empty()||v["stream_id"].asString().size()>256||
       !v["logo_enabled"].isBool()||!v["remove_enabled"].isBool()||
       !rectangle(v["logo_rect"],e.logoRect)||!rectangle(v["remove_rect"],e.removeRect)||
       !integer(v["opacity"],0,100)||!v["frames"].isArray()||v["frames"].size()>60)return false;
    e.logo=v["logo_enabled"].asBool();e.remove=v["remove_enabled"].asBool();
    e.opacity=v["opacity"].asInt();
    if(v["frames"].empty()){if(e.logo)return false;error.clear();return true;}
    if(!integer(v["width"],1,512)||!integer(v["height"],1,256))return false;
    e.width=v["width"].asInt();e.height=v["height"].asInt();
    const std::size_t bytes=static_cast<std::size_t>(e.width)*e.height*4;
    if(bytes*v["frames"].size()>512U*1024U){error="Logo frames exceed 512 KiB decoded";return false;}
    for(const auto& f:v["frames"]){
        if(!f.isObject()||!integer(f["ms"],20,10000)||!f["rgba"].isString())return false;
        Image img;img.ms=f["ms"].asInt();
        if(!decode(f["rgba"].asString(),bytes,img.rgba))return false;
        e.period+=static_cast<unsigned>(img.ms);
        e.frames.push_back(std::move(img));
    }
    error.clear();return true;
}
inline Rect pixels(Rect r,int w,int h) {
    const int x=r.x*w/100,y=r.y*h/100;
    return {x,y,std::max(1,(r.x+r.w)*w/100-x),std::max(1,(r.y+r.h)*h/100-y)};
}
// Approximate delogo: interpolate from surrounding pixels on each I420 plane.
// It masks the mark, not reconstructs details hidden in the original picture.
inline void maskPlane(std::uint8_t* plane,int w,int h,Rect r){
    for(int y=r.y;y<r.y+r.h;++y)for(int x=r.x;x<r.x+r.w;++x){
        int sum=0,n=0;
        if(r.x>0&&r.x+r.w<w){
            sum+=(plane[y*w+r.x-1]*(r.x+r.w-x)+plane[y*w+r.x+r.w]*(x-r.x+1))/(r.w+1);++n;
        }else if(r.x>0){sum+=plane[y*w+r.x-1];++n;}
        else if(r.x+r.w<w){sum+=plane[y*w+r.x+r.w];++n;}
        if(r.y>0&&r.y+r.h<h){
            sum+=(plane[(r.y-1)*w+x]*(r.y+r.h-y)+plane[(r.y+r.h)*w+x]*(y-r.y+1))/(r.h+1);++n;
        }else if(r.y>0){sum+=plane[(r.y-1)*w+x];++n;}
        else if(r.y+r.h<h){sum+=plane[(r.y+r.h)*w+x];++n;}
        if(n)plane[y*w+x]=static_cast<std::uint8_t>(sum/n);
    }
}
inline void mix(std::uint8_t& dst,int src,int a){
    dst=static_cast<std::uint8_t>((dst*(255-a)+std::clamp(src,0,255)*a+127)/255);
}
inline bool render(const Entry& e,codec::RawVideoFrame& f,unsigned elapsedMs){
    const int w=f.width,h=f.height;
    if((!e.logo&&!e.remove)||w<2||h<2||(w&1)||(h&1)||w>8192||h>4320||
       f.i420.size()<static_cast<std::size_t>(w)*h*3/2)return false;
    auto* y=f.i420.data();auto* u=y+static_cast<std::size_t>(w)*h;auto* v=u+static_cast<std::size_t>(w)*h/4;
    if(e.remove){
        maskPlane(y,w,h,pixels(e.removeRect,w,h));
        const auto r=pixels(e.removeRect,w/2,h/2);
        maskPlane(u,w/2,h/2,r);maskPlane(v,w/2,h/2,r);
    }
    if(e.logo&&!e.frames.empty()&&e.period&&e.opacity){
        unsigned phase=elapsedMs%e.period;
        const Image* image=&e.frames.front();
        for(const auto& f:e.frames){image=&f;if(phase<static_cast<unsigned>(f.ms))break;phase-=f.ms;}
        const auto r=pixels(e.logoRect,w,h);
        const auto rgba=[&](int x,int yy){return image->rgba.data()+4*(static_cast<std::size_t>(yy-r.y)*e.height/r.h*e.width+(x-r.x)*e.width/r.w);};
        for(int yy=r.y;yy<r.y+r.h;++yy)for(int x=r.x;x<r.x+r.w;++x){
            const auto* p=rgba(x,yy);const int a=p[3]*e.opacity/100;
            mix(y[yy*w+x],16+((66*p[0]+129*p[1]+25*p[2]+128)>>8),a);
        }
        // Average alpha-weighted chroma over the complete 2x2 cell.
        for(int yy=r.y/2;yy<(r.y+r.h+1)/2;++yy)for(int x=r.x/2;x<(r.x+r.w+1)/2;++x){
            int aSum=0,uSum=0,vSum=0;
            for(int dy=0;dy<2;++dy)for(int dx=0;dx<2;++dx){
                const int px=x*2+dx,py=yy*2+dy;
                if(px<r.x||py<r.y||px>=r.x+r.w||py>=r.y+r.h)continue;
                const auto* p=rgba(px,py);const int a=p[3]*e.opacity/100;
                aSum+=a;uSum+=a*(128+((-38*p[0]-74*p[1]+112*p[2]+128)>>8));
                vSum+=a*(128+((112*p[0]-94*p[1]-18*p[2]+128)>>8));
            }
            if(aSum){mix(u[yy*(w/2)+x],uSum/aSum,aSum/4);mix(v[yy*(w/2)+x],vSum/aSum,aSum/4);}
        }
    }
    return true;
}
class Overlay {
public:
    static Overlay& instance(){static Overlay o;return o;}
    using Entries=std::unordered_map<std::string,std::shared_ptr<const Entry>>;
    static bool prepare(const Json::Value& list,Entries& next,std::string& error){
        next.clear();
        if(!list.isArray()||list.size()>64){error="Expected at most 64 graphics entries";return false;}
        std::size_t total=0;
        for(const auto& item:list){
            auto e=std::make_shared<Entry>();
            if(!parse(item,*e,error))return false;
            for(const auto& f:e->frames)total+=f.rgba.size();
            if(total>8U*1024U*1024U){error="Graphics storage exceeds 8 MiB decoded";return false;}
            if(!next.emplace(item["stream_id"].asString(),e).second){error="Duplicate graphics stream";return false;}
        }
        return true;
    }
    void apply(Entries next){
        std::lock_guard<std::mutex> lock(mu_);
        // Keep animation phase on unaffected channels after a settings save.
        for(auto& kv:next){
            auto it=entries_.find(kv.first);
            if(it==entries_.end())continue;
            const auto& a=*it->second;const auto& b=*kv.second;
            bool same=a.width==b.width&&a.height==b.height&&a.frames.size()==b.frames.size();
            if(same)for(std::size_t i=0;i<a.frames.size();++i)
                if(a.frames[i].ms!=b.frames[i].ms||a.frames[i].rgba!=b.frames[i].rgba){same=false;break;}
            if(same){
                auto copy=std::make_shared<Entry>(b);copy->epoch=a.epoch;kv.second=copy;
            }
        }
        entries_=std::move(next);
    }
    std::shared_ptr<const Entry> get(const std::string& id){
        std::lock_guard<std::mutex> lock(mu_);
        const auto it=entries_.find(id);return it==entries_.end()?nullptr:it->second;
    }
    bool requested(const std::string& id){const auto e=get(id);return e&&(e->logo||e->remove);}
    bool draw(const std::string& id,codec::RawVideoFrame& frame){
        const auto e=get(id);if(!e)return false;
        const auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now()-e->epoch).count();
        return render(*e,frame,static_cast<unsigned>(e->period?ms%e->period:0));
    }
private:
    std::mutex mu_;Entries entries_;
};
} // namespace dvbstreamer5::media::graphics
