#include "media/Mp3Encoder.h"
#include "media/Mp3PcmTimeline.h"
#include <array>
#include <cstdlib>
#include <iostream>
#include <cmath>
using dvbstreamer5::media::Mp3Encoder;
using dvbstreamer5::media::transcode::Mp3PcmTimeline;
static void req(bool ok,const char* why){if(!ok){std::cerr<<why<<'\n';std::exit(1);}}
static std::uint64_t run(unsigned bitrate,bool low){
    Mp3Encoder enc; Mp3PcmTimeline timeline; std::string err;
    req(enc.initialize(48000,2,bitrate,err,low),err.c_str());
    std::array<std::int16_t,2304> pcm{};
    std::uint64_t first=0,maxPending=0,pts=90000,emitted=0;
    auto check=[&](const std::vector<std::uint8_t>& bytes){
        const auto size=enc.frameSizeBytes();
        req(size && bytes.size()%size==0,"complete MP3 frames");
        for(std::size_t o=0;o<bytes.size();o+=size){
            req(bytes[o]==0xff && (bytes[o+1]&0xfe)==0xfa,"MPEG1 Layer III sync");
            req((bytes[o+2]&0x0e)==4,"48kHz no padding");
            const auto g=timeline.take(1);
            req(g.valid && g.count==1 && g.pts==pts+emitted*2160ULL,"continuous PCM clock");
            ++emitted;
        }
    };
    for(unsigned i=0;i<100;++i){
        for(unsigned j=0;j<1152;++j) pcm[2*j]=pcm[2*j+1]=static_cast<std::int16_t>(12000*std::sin(6.283185307179586*440*(i*1152+j)/48000));
        req(timeline.submit(1152,pts+i*2160ULL,true),"PCM timing");
        std::vector<std::uint8_t> bytes;
        req(enc.encodeInterleaved(pcm.data(),1152,bytes,err),err.c_str());
        if(!bytes.empty() && !first)first=(i+1)*24ULL;
        check(bytes);
        req(enc.completeFrames()==emitted,"frame telemetry");
        if(i>=10)maxPending=std::max(maxPending,enc.pendingPcmSamples());
    }
    std::vector<std::uint8_t> tail;req(enc.finish(tail,err),err.c_str());check(tail);
    req(enc.pendingPcmSamples()==0 && emitted>=100,"flush all PCM");
    std::cout<<"bitrate="<<bitrate<<" low_delay="<<low<<" first_ms="<<first<<" steady_pending_ms="<<maxPending/48<<'\n';
    return maxPending;
}
int main(){
    for(unsigned b:{128000U,192000U,256000U}){
        auto normal=run(b,false), low=run(b,true);
        req(low<=normal,"low-delay must not increase buffered samples");
    }
    std::cout<<"V656 MP3 encoder: OK\n";
}
