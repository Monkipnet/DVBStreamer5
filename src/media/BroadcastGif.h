#pragma once
#include <jsoncpp/json/json.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include <stdexcept>

namespace dvbstreamer5::media::graphics {
// Bounded GIF87a/89a decoder for administrator uploads. No external process,
// file paths, new runtime libraries, or browser-specific image decoder.
// Each frame is composited on the logical screen, including interlace,
// transparency, local palettes and disposal 2/3, before downscaling.
namespace gif {
using Bytes=std::vector<std::uint8_t>;
inline constexpr std::size_t maxUpload=4U*1024U*1024U;
inline constexpr std::size_t maxWork=32U*1024U*1024U;
inline constexpr std::size_t maxDecoded=512U*1024U;
inline void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
struct Reader{
    const std::string& data;std::size_t pos=0;
    unsigned byte(){check(pos<data.size(),"Truncated GIF");return static_cast<unsigned char>(data[pos++]);}
    unsigned word(){const auto a=byte();return a|(byte()<<8);}
    Bytes blocks(){
        Bytes out;
        for(unsigned n=byte();n;n=byte()){
            check(n<=data.size()-pos,"Truncated GIF block");
            out.insert(out.end(),data.begin()+pos,data.begin()+pos+n);pos+=n;
        }
        return out;
    }
};
using Color=std::array<std::uint8_t,4>;
using Palette=std::vector<Color>;
inline Palette palette(Reader& r,unsigned n){
    Palette p; p.reserve(n);
    for(unsigned i=0;i<n;++i){Color c{};for(unsigned j=0;j<3;++j)c[j]=r.byte();c[3]=255;p.push_back(c);}
    return p;
}
inline Bytes lzw(const Bytes& data,unsigned minimum,std::size_t expected){
    check(minimum>=2&&minimum<=8,"Invalid GIF LZW size");
    const unsigned clear=1U<<minimum,stop=clear+1;
    std::array<unsigned,4096> prefix{};
    std::array<std::uint8_t,4096> suffix{},stack{};
    unsigned size=minimum+1,next=stop+1,previous=0,first=0;
    bool have=false,ended=false;
    std::size_t bit=0;
    Bytes out;out.reserve(expected);
    while(bit+size<=data.size()*8){
        unsigned code=0;
        for(unsigned i=0;i<size;++i,++bit)code|=((data[bit/8]>>(bit%8))&1U)<<i;
        if(code==clear){size=minimum+1;next=stop+1;have=false;continue;}
        if(code==stop){ended=true;break;}
        const unsigned original=code;
        unsigned n=0;
        if(code==next&&have){stack[n++]=static_cast<std::uint8_t>(first);code=previous;}
        else check(code<next,"Invalid GIF LZW code");
        while(code>=clear){
            check(code>stop&&code<next&&n<4095,"Invalid GIF LZW chain");
            stack[n++]=suffix[code];code=prefix[code];
        }
        first=code;stack[n++]=static_cast<std::uint8_t>(code);
        check(n<=expected-out.size(),"GIF raster exceeds image dimensions");
        while(n)out.push_back(stack[--n]);
        if(have&&next<4096){
            prefix[next]=previous;suffix[next]=static_cast<std::uint8_t>(first);++next;
            if(next==(1U<<size)&&size<12)++size;
        }
        previous=original;have=true;
    }
    check(ended&&out.size()==expected,"Incomplete GIF raster");
    return out;
}
inline std::string base64(const Bytes& bytes){
    static constexpr char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;out.reserve(4*((bytes.size()+2)/3));
    for(std::size_t i=0;i<bytes.size();i+=3){
        const unsigned a=bytes[i],b=i+1<bytes.size()?bytes[i+1]:0,c=i+2<bytes.size()?bytes[i+2]:0;
        out+=alphabet[a>>2];out+=alphabet[((a&3)<<4)|(b>>4)];
        out+=i+1<bytes.size()?alphabet[((b&15)<<2)|(c>>6)]:'=';
        out+=i+2<bytes.size()?alphabet[c&63]:'=';
    }
    return out;
}
struct Control{unsigned delay=100,disposal=0;int transparent=-1;};
struct Frame{unsigned x=0,y=0,w=0,h=0,minimum=0;bool interlace=false;Palette colors;Bytes codes;Control control;};
inline Json::Value decode(const std::string& data){
    check(data.size()>=13&&data.size()<=maxUpload,"GIF file size must be 13 bytes to 4 MiB");
    check(data.compare(0,6,"GIF87a")==0||data.compare(0,6,"GIF89a")==0,"Invalid GIF signature");
    Reader r{data,6};const unsigned w=r.word(),h=r.word(),flags=r.byte(),bg=r.byte();r.byte();
    check(w&&h&&w<=2048&&h<=2048,"GIF dimensions exceed 2048 x 2048");
    const auto global=(flags&128)?palette(r,2U<<(flags&7)):Palette{};
    std::vector<Frame> frames;Control gce;bool trailer=false;
    while(r.pos<data.size()){
        const auto tag=r.byte();
        if(tag==0x3b){trailer=true;break;}
        if(tag==0x21){
            const auto ext=r.byte();
            if(ext==0xf9){
                check(r.byte()==4,"Invalid GIF control block");
                const auto p=r.byte(),delay=r.word(),index=r.byte();
                check(r.byte()==0,"Invalid GIF control terminator");
                gce.disposal=(p>>2)&7;gce.transparent=(p&1)?static_cast<int>(index):-1;
                gce.delay=std::clamp(delay?delay*10U:100U,20U,10000U);
            }else{
                (void)r.blocks();
                if(ext==0x01)gce=Control{}; // plain text consumes the GCE
            }
            continue;
        }
        check(tag==0x2c,"Invalid GIF image marker");
        check(frames.size()<60,"GIF exceeds 60 frames");
        check(static_cast<std::size_t>(w)*h*(frames.size()+1)<=maxWork,"GIF decoded work limit exceeded");
        Frame f;f.x=r.word();f.y=r.word();f.w=r.word();f.h=r.word();const auto p=r.byte();
        check(f.w&&f.h&&f.x+f.w<=w&&f.y+f.h<=h,"GIF frame outside canvas");
        f.interlace=(p&64)!=0;
        f.colors=(p&128)?palette(r,2U<<(p&7)):global;
        check(!f.colors.empty(),"GIF missing color palette");
        f.minimum=r.byte();f.codes=r.blocks();f.control=gce;gce=Control{};
        frames.push_back(std::move(f));
    }
    check(trailer&&!frames.empty(),"GIF has no complete animation");
    const auto n=frames.size();
    const double scale=std::min({1.0,512.0/w,256.0/h,std::sqrt(double(maxDecoded)/(4.0*n*w*h))});
    unsigned ow=std::max(1U,static_cast<unsigned>(w*scale)),oh=std::max(1U,static_cast<unsigned>(h*scale));
    while(static_cast<std::size_t>(ow)*oh*4*n>maxDecoded){if(ow>=oh&&ow>1)--ow;else if(oh>1)--oh;else break;}
    const Color transparent{0,0,0,0};
    const Color background=bg<global.size()?global[bg]:transparent;
    // Transparent first frame implies a transparent logical background.
    const Color initial=frames.front().control.transparent>=0?transparent:background;
    std::vector<Color> canvas(static_cast<std::size_t>(w)*h,initial),previous;
    Json::Value result(Json::objectValue);result["width"]=ow;result["height"]=oh;
    result["frames"]=Json::Value(Json::arrayValue);
    for(const auto& f:frames){
        if(f.control.disposal==3)previous=canvas;
        const auto indices=lzw(f.codes,f.minimum,static_cast<std::size_t>(f.w)*f.h);
        std::size_t index=0;
        auto row=[&](unsigned y){
            for(unsigned x=0;x<f.w;++x){
                const auto c=indices[index++];
                if(static_cast<int>(c)==f.control.transparent)continue;
                check(c<f.colors.size(),"GIF palette index out of range");
                canvas[static_cast<std::size_t>(f.y+y)*w+f.x+x]=f.colors[c];
            }
        };
        if(f.interlace){for(unsigned y=0;y<f.h;y+=8)row(y);for(unsigned y=4;y<f.h;y+=8)row(y);
            for(unsigned y=2;y<f.h;y+=4)row(y);for(unsigned y=1;y<f.h;y+=2)row(y);}
        else for(unsigned y=0;y<f.h;++y)row(y);
        Bytes rgba;rgba.reserve(static_cast<std::size_t>(ow)*oh*4);
        for(unsigned y=0;y<oh;++y)for(unsigned x=0;x<ow;++x){
            const auto& c=canvas[static_cast<std::size_t>(y*h/oh)*w+x*w/ow];
            rgba.insert(rgba.end(),c.begin(),c.end());
        }
        Json::Value frame(Json::objectValue);frame["ms"]=f.control.delay;frame["rgba"]=base64(rgba);
        result["frames"].append(frame);
        if(f.control.disposal==2){
            const Color fill=f.control.transparent>=0?transparent:background;
            for(unsigned y=0;y<f.h;++y)std::fill_n(canvas.begin()+static_cast<std::size_t>(f.y+y)*w+f.x,f.w,fill);
        }else if(f.control.disposal==3)canvas.swap(previous);
    }
    return result;
}
} // namespace gif
} // namespace dvbstreamer5::media::graphics
