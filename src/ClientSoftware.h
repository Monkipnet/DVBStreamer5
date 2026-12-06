#pragma once
#include "AppVersion.h"
#include <string>
#include <string_view>
#include <utility>

namespace dvbstreamer5::client_software {
// Only bounded, predefined labels and numeric product versions are retained.
// Never persist arbitrary User-Agent or Stream ID (may contain access tokens).
inline std::string lower(std::string_view v) {
    std::string s(v.substr(0,1024));
    for(char& c:s)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
    return s;
}
inline std::string own(){return std::string("DVBStreamer5/")+app::kProgramVersion;}
inline std::string ownVersion(std::string_view v){
    constexpr std::string_view p="DVBStreamer5/";
    if(v.substr(0,p.size())!=p)return {};
    v.remove_prefix(p.size());
    if(v.empty()||v.size()>24||v.front()=='.'||v.back()=='.')return {};
    bool dot=false;
    for(char c:v){if(c=='.'){if(dot)return {};dot=true;}else if(c>='0'&&c<='9')dot=false;else return {};}
    return "DVBStreamer5 "+std::string(v);
}
inline std::string srt(std::string_view sid){
    // The entire explicitly advertised ID must match. Never parse or expose
    // arbitrary routing/authentication fields.
    return ownVersion(sid);
}
inline std::string http(std::string_view ua,std::string_view marker={}){
    if(auto v=ownVersion(marker);!v.empty())return v;
    auto a=lower(ua);
    auto pos=a.find("dvbstreamer5");
    if(pos!=std::string::npos){
        auto end=ua.find_first_of(" ;()\t\r\n",pos);
        if(auto v=ownVersion(ua.substr(pos,end==std::string_view::npos?end:end-pos));!v.empty())return v;
        return "DVBStreamer5";
    }
    for(const auto& entry:{std::pair<const char*,const char*>{"vlc/","VLC"},{"libvlc","VLC"},{"lavf/","FFmpeg / libavformat"},{"ffmpeg","FFmpeg"},{"gstreamer","GStreamer"},{"flussonic","Flussonic"},{"astra","Astra"},{"tsp/","TSDuck"},{"kodi","Kodi"},{"mpv","mpv"},{"exoplayer","ExoPlayer"},{"curl/","curl"},{"wget/","Wget"},{"mozilla/","Browser / Mozilla"}})
        if(a.find(entry.first)!=std::string::npos)return entry.second;
    return {};
}
template<class Options> void advertiseHttp(Options& o){
    if(o.userAgent.empty()||o.userAgent=="Mozilla/5.0 DVBStreamer5")
        o.userAgent="Mozilla/5.0 "+own();
    for(const auto& h:o.headers)if(lower(h.first)=="x-dvbstreamer5-client")return;
    o.headers.emplace_back("X-DVBStreamer5-Client",own());
}
}
