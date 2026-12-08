#pragma once
#include "AppVersion.h"
#include "BillingDiscoverySnapshot.h"
#include "StreamAuthApiKey.h"
#include <boost/beast/http.hpp>
#include <jsoncpp/json/json.h>
#include <openssl/hmac.h>
#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <memory>
#include <cstdlib>
#include <cstdio>
#include <set>
#include <string>
#include <vector>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace dvbstreamer5::billing {
namespace bh=boost::beast::http;
namespace keys=dvbstreamer5::stream_auth::api_key;
using Clock=std::chrono::steady_clock;
using Request=bh::request<bh::string_body>;
using Response=bh::response<bh::string_body>;
inline constexpr std::size_t kMaxReply=1024U*1024U;
inline bool discoveryPath(const std::string& p) {
    return p=="/api/billing" || p.rfind("/api/billing/",0)==0 || p.rfind("/api/billing?",0)==0;
}
inline bool adminPath(const std::string& p) {return p.rfind("/api/billing-admin/",0)==0;}
inline std::string json(const Json::Value& v) {
    Json::StreamWriterBuilder w;w["indentation"]="";w["emitUTF8"]=true;
    return Json::writeString(w,v);
}
inline bool parse(const std::string& s,Json::Value& v) {
    Json::CharReaderBuilder b;b["rejectDupKeys"]=true;b["failIfExtra"]=true;
    b["allowComments"]=false;b["collectComments"]=false;b["stackLimit"]=64;
    std::unique_ptr<Json::CharReader> r(b.newCharReader());std::string err;
    return r->parse(s.data(),s.data()+s.size(),&v,&err)&&v.isObject();
}
inline bool readFile(const std::filesystem::path& p,std::size_t max,Json::Value& v) {
    std::error_code ec;auto n=std::filesystem::file_size(p,ec);
    if(ec||n>max)return false;
    std::ifstream in(p,std::ios::binary);if(!in)return false;
    std::string buf(static_cast<std::size_t>(n),'\0');
    if(!in.read(buf.data(),static_cast<std::streamsize>(n))||in.peek()!=EOF)return false;
    return parse(buf,v);
}
// Private sidecar: no general config save, no firewall apply, no media changes.
inline bool persist(const std::filesystem::path& p,const Json::Value& v) {
    auto data=json(v);auto pattern=p.string()+".tmp.XXXXXX";
    std::vector<char> tmp(pattern.begin(),pattern.end());tmp.push_back('\0');
    int fd=::mkstemp(tmp.data());if(fd<0)return false;
    bool ok=::fchmod(fd,0600)==0;std::size_t at=0;
    while(ok&&at<data.size()){
        auto n=::write(fd,data.data()+at,data.size()-at);
        if(n<0&&errno==EINTR)continue;
        if(n<=0){ok=false;break;}at+=static_cast<std::size_t>(n);
    }
    if(ok)ok=::fsync(fd)==0;
    if(::close(fd)!=0)ok=false;
    if(ok)ok=::rename(tmp.data(),p.c_str())==0;
    if(!ok){::unlink(tmp.data());return false;}
    int dir=::open(p.parent_path().c_str(),O_RDONLY|O_DIRECTORY);
    // rename already committed: do not revert runtime state after a directory
    // fsync failure. A later power loss may lose this settings transaction.
    if(dir>=0){(void)::fsync(dir);::close(dir);}
    return true;
}
inline std::string mac(const std::string& secret,const std::string& value) {
    std::array<unsigned char,EVP_MAX_MD_SIZE> out{};unsigned int len=0;
    if(secret.empty()||!HMAC(EVP_sha256(),secret.data(),static_cast<int>(secret.size()),
            reinterpret_cast<const unsigned char*>(value.data()),value.size(),out.data(),&len)||len!=32)
        return {};
    return keys::hex(out.data(),len);
}
inline bool safeId(const std::string& s) {
    if(s.empty()||s.size()>128||s.find("..")!=std::string::npos)return false;
    for(unsigned char c:s)if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||
        (c>='0'&&c<='9')||c=='_'||c=='-'||c=='.'||c==':'))return false;
    return true;
}
inline bool safeName(const std::string& s) {
    if(s.empty()||s.size()>256||s.find("://")!=std::string::npos||
       s.find_first_of("/\\?@=")!=std::string::npos)return false;
    // Validate UTF-8 and reject control characters including C1.
    for(std::size_t i=0;i<s.size();){
        unsigned char c=s[i++];unsigned n=0;std::uint32_t cp=0,min=0;
        if(c<0x80){cp=c;}
        else if(c>=0xc2&&c<=0xdf){n=1;cp=c&31;min=0x80;}
        else if(c>=0xe0&&c<=0xef){n=2;cp=c&15;min=0x800;}
        else if(c>=0xf0&&c<=0xf4){n=3;cp=c&7;min=0x10000;}
        else return false;
        if(i+n>s.size())return false;
        for(unsigned j=0;j<n;++j){unsigned char b=s[i++];if((b&0xc0)!=0x80)return false;cp=(cp<<6)|(b&63);}
        if(cp<min||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff)||cp<32||(cp>=127&&cp<=159))return false;
    }
    return true;
}
inline std::string str(const Json::Value& o,const char* k) {return o[k].isString()?o[k].asString():std::string{};}
inline bool flag(const Json::Value& o,const char* k) {return o[k].isBool()&&o[k].asBool();}
inline std::string output(std::string s) {
    if(s.size()>32)return {};
    for(char& c:s)if(c>='A'&&c<='Z')c=static_cast<char>(c-'A'+'a');
    if(s=="udp_cbr"||s=="udpcbr")s="udp-cbr";
    if(s=="udp_vbr"||s=="udpvbr")s="udp-vbr";
    static const std::set<std::string> permitted{"udp","udp-cbr","udp-vbr","rtp","srt","http","hls","rtsp","rtmp","youtube"};
    return permitted.count(s)?s:std::string{};
}
inline bool catalog(const Json::Value& cfg,bool filtered,std::vector<Json::Value>& rows) {
    rows.clear();
    if(!cfg["streams"].isArray()||cfg["streams"].size()>kMaxRows)return false;
    std::set<std::string> ids;
    for(const auto& stream:cfg["streams"]){
        if(!stream.isObject())return false;
        auto id=str(stream,"id");
        if(!safeId(id)||!ids.insert(id).second)return false;
        Json::Value r(Json::objectValue);r["id"]=id;
        auto name=str(stream,"name");r["name"]=safeName(name)?name:id;
        auto tvg=str(stream,"tvg_id");r["tvg_id"]=safeId(tvg)?tvg:"";
        std::set<std::string> out;
        auto add=[&](const Json::Value& o){auto type=output(str(o,"output_type"));if(!type.empty())out.insert(type);};
        add(stream);
        if(stream["additional_outputs"].isArray()){
            if(stream["additional_outputs"].size()>128)return false;
            for(const auto& x:stream["additional_outputs"])if(x.isObject())add(x);
        }
        r["outputs"]=Json::Value(Json::arrayValue);for(const auto& x:out)r["outputs"].append(x);
        auto mode=str(stream,"stream_auth_mode");
        r["authorization_required"]=mode=="on"||(mode!="off"&&flag(cfg,"stream_auth_backend_enabled"))||filtered;
        r["active"]=false;rows.push_back(std::move(r));
    }
    std::sort(rows.begin(),rows.end(),[](const auto& a,const auto& b){return a["id"].asString()<b["id"].asString();});
    return true;
}
struct Page {std::size_t limit=100;std::string cursor;};
inline bool parsePage(const std::string& q,Page& p) {
    if(q.empty())return true;
    if(q.size()>256)return false;
    bool limit=false,cursor=false;
    std::size_t start=0;
    while(start<q.size()){
        auto end=q.find('&',start);auto x=q.substr(start,end==std::string::npos?end:end-start);
        auto eq=x.find('=');if(eq==std::string::npos)return false;
        auto name=x.substr(0,eq),v=x.substr(eq+1);
        if(name=="limit"&&!limit){
            if(v.empty()||v.size()>3)return false;
            unsigned n=0;for(char c:v){if(c<'0'||c>'9')return false;n=n*10+static_cast<unsigned>(c-'0');}
            if(n<1||n>500)return false;
            p.limit=n;limit=true;
        }else if(name=="cursor"&&!cursor&&keys::isLowerHex(v)){p.cursor=v;cursor=true;}
        else return false;
        if(end==std::string::npos)break;
        start=end+1;if(start==q.size())return false;
    }
    return true;
}
inline bool paginate(const std::vector<Json::Value>& rows,const char* field,const char* id,
                     const std::string& secret,const Page& p,Json::Value& reply) {
    auto cursor=[&](const Json::Value& r){return mac(secret,std::string(field)+"\n"+r[id].asString());};
    std::size_t i=0;
    if(!p.cursor.empty()){
        for(;i<rows.size();++i)if(cursor(rows[i])==p.cursor)break;
        if(i==rows.size())return false;
        ++i;
    }
    reply["api_version"]=1;reply[field]=Json::Value(Json::arrayValue);reply["next_cursor"]=Json::Value();
    std::size_t used=0;
    for(;i<rows.size()&&reply[field].size()<p.limit;++i){
        // Conservative size budget, including commas and envelope.
        auto size=json(rows[i]).size()+1U;
        if(used+size>kMaxReply-4096U)break;
        used+=size;reply[field].append(rows[i]);
    }
    if(i<rows.size()&&reply[field].size()>0)reply["next_cursor"]=cursor(rows[i-1]);
    return true;
}
inline bool loopback(const std::string& peer) {
    boost::system::error_code ec;auto a=boost::asio::ip::make_address(keys::normalizedAddress(peer),ec);
    return !ec&&a.is_loopback();
}
// Administrative panel access is limited to authenticated local/private peers.
// This does not expand the machine-to-machine discovery allowlist.
inline bool localAdminPeer(const std::string& peer) {
    boost::system::error_code ec;
    const auto a=boost::asio::ip::make_address(keys::normalizedAddress(peer),ec);
    if(ec)return false;
    if(a.is_loopback())return true;
    if(a.is_v4()){
        const auto b=a.to_v4().to_bytes();
        return b[0]==10||(b[0]==172&&b[1]>=16&&b[1]<=31)||
               (b[0]==192&&b[1]==168);
    }
    const auto b=a.to_v6().to_bytes();
    return (b[0]&0xfe)==0xfc; // IPv6 unique-local fc00::/7
}
// Billing-specific allowlist: exact local IPs and IPv4 private CIDRs.
// Keep the independent middleware key policy unchanged.
inline bool billingPeerList(const std::string& csv,const std::string* peer=nullptr,
                            bool* loopbackOnly=nullptr) {
    if(csv.empty()||csv.size()>1024U)return false;
    std::string candidate=peer?keys::normalizedAddress(*peer):std::string{};
    if(peer&&(candidate.empty()||!localAdminPeer(candidate)))return false;
    bool matched=false,onlyLoopback=true;
    std::size_t count=0;
    std::string token;
    const auto commit=[&](){
        if(token.empty())return true;
        if(++count>32U)return false;
        const auto slash=token.find('/');
        const auto address=keys::normalizedAddress(token.substr(0,slash));
        if(address.empty()||!localAdminPeer(address))return false;
        if(slash==std::string::npos){
            onlyLoopback=onlyLoopback&&loopback(address);
            matched=matched||(peer&&candidate==address);
        }else{
            // Only canonical, explicitly private IPv4 subnets are accepted.
            boost::system::error_code ec;
            const auto a=boost::asio::ip::make_address(address,ec);
            if(ec||!a.is_v4()||loopback(address)||token.find(':')!=std::string::npos)return false;
            const auto bits=token.substr(slash+1);
            if(bits.empty()||bits.size()>2)return false;
            unsigned prefix=0;
            for(unsigned char c:bits){
                if(c<'0'||c>'9')return false;
                prefix=prefix*10U+(c-'0');
            }
            const auto b=a.to_v4().to_bytes();
            const unsigned minimum=b[0]==10?8U:b[0]==172?12U:16U;
            if(prefix<minimum||prefix>32U)return false;
            const std::uint32_t mask=0xffffffffU<<(32U-prefix);
            const auto net=a.to_v4().to_uint();
            if((net&mask)!=net)return false;
            onlyLoopback=false;
            if(peer){
                boost::system::error_code pe;
                const auto p=boost::asio::ip::make_address(candidate,pe);
                if(!pe&&p.is_v4()&&(p.to_v4().to_uint()&mask)==net)matched=true;
            }
        }
        token.clear();
        return true;
    };
    for(unsigned char c:csv){
        if(c==','||c==';'||std::isspace(c)){if(!commit())return false;}
        else token.push_back(static_cast<char>(c));
    }
    if(!commit()||!count)return false;
    if(loopbackOnly)*loopbackOnly=onlyLoopback;
    return !peer||matched;
}
inline std::string credential(const Request& req) {
    if(req.count("X-API-Key")>1||req.count(bh::field::authorization)>1||
       req.count(bh::field::cookie)>0)return {};
    const auto k=req.find("X-API-Key"), a=req.find(bh::field::authorization);
    if(k!=req.end()&&a!=req.end())return {};
    if(k!=req.end())return std::string(k->value());
    if(a!=req.end()){auto v=std::string(a->value());if(v.rfind("Bearer ",0)==0)return v.substr(7);}
    return {};
}
struct Settings {
    bool enabled=false;
    std::string digest,instance,allowed="127.0.0.1,::1";
    Json::Value disk() const {
        Json::Value v(Json::objectValue);v["enabled"]=enabled;v["key_sha256"]=digest;
        v["instance_id"]=instance;v["allowed_ips"]=allowed;return v;
    }
    Json::Value publicView() const {
        Json::Value v(Json::objectValue);v["enabled"]=enabled;v["key_configured"]=!digest.empty();
        v["instance_id"]=instance;v["allowed_ips"]=allowed;v["requests_per_minute"]=60;
        bool onlyLoopback=true;
        (void)billingPeerList(allowed,nullptr,&onlyLoopback);
        v["loopback_only"]=onlyLoopback;return v;
    }
    static bool validIps(const std::string& s) {
        return billingPeerList(s);
    }
    bool load(const Json::Value& v) {
        if(!v["enabled"].isBool()||!v["key_sha256"].isString()||
           !v["instance_id"].isString()||!v["allowed_ips"].isString())return false;
        Settings s;s.enabled=flag(v,"enabled");s.digest=str(v,"key_sha256");
        s.instance=str(v,"instance_id");s.allowed=str(v,"allowed_ips");
        if((!s.digest.empty()&&!keys::isLowerHex(s.digest))||!keys::isLowerHex(s.instance)||
           !validIps(s.allowed)||(s.enabled&&s.digest.empty()))return false;
        *this=std::move(s);return true;
    }
};
struct Rate {
    Clock::time_point from{};unsigned used=0;
    bool take(Clock::time_point now) {
        if(from==Clock::time_point{}||now-from>=std::chrono::minutes(1)){from=now;used=0;}
        if(used>=60)return false;
        ++used;return true;
    }
};
inline Response response(const Request& req,bh::status code,const Json::Value& v) {
    Response r{code,req.version()};r.set(bh::field::server,"DVBStreamer5");
    r.set(bh::field::content_type,"application/json; charset=utf-8");
    r.set(bh::field::cache_control,"no-store, private");
    r.set("X-Content-Type-Options","nosniff");r.keep_alive(false);r.body()=json(v);r.prepare_payload();
    if(code==bh::status::too_many_requests)r.set(bh::field::retry_after,"60");
    if(code==bh::status::method_not_allowed)r.set(bh::field::allow,"GET");
    return r;
}
inline Response error(const Request& req,bh::status code,const char* message){
    Json::Value v(Json::objectValue);v["error"]=message;return response(req,code,v);
}

class Module {
public:
    using Provider=std::function<bool(bool,Snapshot&)>;
    explicit Module(std::filesystem::path dir):dir_(std::move(dir)){
        Json::Value v;
        // Never enable from a loose-permission file or a symbolic link.
        struct stat info{};
        if(::lstat(settingsPath().c_str(),&info)==0&&S_ISREG(info.st_mode)&&
           (info.st_mode&077)==0&&readFile(settingsPath(),8192,v))
            (void)settings_.load(v);
    }
    // Only called on the reserved namespace. No work/allocations for normal
    // packet output; no new threads, timers or outbound Billing requests.
    Response discover(const Request& req,const std::string& peer,const Provider& provider) {
        std::unique_lock<std::mutex> lock(mutex_,std::try_to_lock);
        if(!lock)return error(req,bh::status::service_unavailable,"snapshot_unavailable");
        if(!settings_.enabled)return error(req,bh::status::not_found,"not_found");
        if(!billingPeerList(settings_.allowed,&peer))
            return error(req,bh::status::forbidden,"peer_forbidden");
        if(!keys::matches(settings_.digest,credential(req))){
            if(!denied_.take(Clock::now()))return error(req,bh::status::too_many_requests,"rate_limit");
            return error(req,bh::status::unauthorized,"invalid_key");
        }
        if(!rate_.take(Clock::now()))return error(req,bh::status::too_many_requests,"rate_limit");
        if(req.method()!=bh::verb::get)return error(req,bh::status::method_not_allowed,"method_not_allowed");
        if(req.count(bh::field::transfer_encoding)||req.count(bh::field::content_length)>1||
           (req.count(bh::field::content_length)&&req[bh::field::content_length]!="0")||!req.body().empty())
            return error(req,bh::status::bad_request,"invalid_request");
        auto target=std::string(req.target());auto q=target.find('?');
        auto path=target.substr(0,q);auto query=q==std::string::npos?std::string{}:target.substr(q+1);
        Json::Value reply(Json::objectValue);reply["api_version"]=1;
        if(path=="/api/billing/v1/capabilities"){
            if(q!=std::string::npos)return error(req,bh::status::bad_request,"invalid_parameters");
            reply["program_version"]=app::kProgramVersion;reply["instance_id"]=settings_.instance;
            for(const auto* f:{"channels","sessions","cluster_route","hls","http_ts","srt"})reply["capabilities"][f]=true;
            return response(req,bh::status::ok,reply);
        }
        const bool sessions=path=="/api/billing/v1/sessions";
        if(!sessions&&path!="/api/billing/v1/channels")return error(req,bh::status::not_found,"not_found");
        Page p;if(!parsePage(query,p)||(q!=std::string::npos&&query.empty()))return error(req,bh::status::bad_request,"invalid_parameters");
        if(generation_.empty())generation_=keys::generate();
        if(generation_.empty())return error(req,bh::status::service_unavailable,"snapshot_unavailable");
        try{
            if(!refreshCatalog())return error(req,bh::status::service_unavailable,"snapshot_unavailable");
            Snapshot snap;if(!provider(sessions,snap))return error(req,bh::status::service_unavailable,"snapshot_unavailable");
            std::vector<Json::Value> rows;
            if(snap.active.size()>kMaxRows||snap.viewers.size()>kMaxRows)return error(req,bh::status::service_unavailable,"snapshot_unavailable");
            if(sessions){
                std::set<std::string> channels;for(const auto& r:catalog_)channels.insert(r["id"].asString());
                for(const auto& v:snap.viewers){
                    if(!channels.count(v.channel)||v.connections==0)continue;
                    const auto proto=v.protocol=="mpegts"?"http":v.protocol;
                    if(proto!="http"&&proto!="hls"&&proto!="srt"&&proto!="rtsp"&&proto!="rtmp")continue;
                    const auto sid=mac(generation_,settings_.instance+"\n"+v.identity+"\n"+std::to_string(v.started.time_since_epoch().count()));
                    if(sid.empty())return error(req,bh::status::service_unavailable,"snapshot_unavailable");
                    auto started=std::chrono::duration_cast<std::chrono::seconds>((wallAnchor_+(v.started-steadyAnchor_)).time_since_epoch()).count();
                    auto idle=v.protocol=="hls"?std::chrono::duration_cast<std::chrono::seconds>(Clock::now()-v.last).count():0;
                    Json::Value r(Json::objectValue);r["session_id"]=sid;r["channel_id"]=v.channel;r["protocol"]=proto;
                    r["connections"]=Json::UInt64(v.connections);r["started_at"]=Json::Int64(std::max<std::int64_t>(0,started));
                    r["idle_seconds"]=Json::UInt64(std::max<std::int64_t>(0,idle));rows.push_back(std::move(r));
                }
                std::sort(rows.begin(),rows.end(),[](const auto& a,const auto& b){return a["session_id"].asString()<b["session_id"].asString();});
            }else{
                rows=catalog_;std::set<std::string> active(snap.active.begin(),snap.active.end());
                for(auto& r:rows)r["active"]=active.count(r["id"].asString())!=0;
            }
            if(!paginate(rows,sessions?"sessions":"channels",sessions?"session_id":"id",generation_,p,reply))
                return error(req,bh::status::bad_request,"invalid_cursor");
            auto r=response(req,bh::status::ok,reply);
            if(r.body().size()>kMaxReply)return error(req,bh::status::service_unavailable,"snapshot_unavailable");
            return r;
        }catch(...){return error(req,bh::status::service_unavailable,"snapshot_unavailable");}
    }
    // Caller must apply existing authenticated panel + CSRF policy first.
    Response admin(const Request& req,const std::string& peer,bool panel) {
        if(!panel||!localAdminPeer(peer)||req.count("X-API-Key"))
            return error(req,bh::status::forbidden,"admin_required");
        std::unique_lock<std::mutex> lock(mutex_,std::try_to_lock);
        if(!lock)return error(req,bh::status::service_unavailable,"snapshot_unavailable");
        const auto target=std::string(req.target());
        if(target=="/api/billing-admin/settings"&&req.method()==bh::verb::get)
            return response(req,bh::status::ok,settings_.publicView());
        if(req.method()!=bh::verb::post||req["X-Requested-With"]!="DVBStreamer5"||req.body().size()>4096)
            return error(req,bh::status::forbidden,"admin_required");
        Settings next=settings_;std::string raw;
        if(target=="/api/billing-admin/save"){
            Json::Value data;
            if(!parse(req.body(),data)||!data["enabled"].isBool()||!data["allowed_ips"].isString())
                return error(req,bh::status::bad_request,"invalid_parameters");
            next.enabled=flag(data,"enabled");next.allowed=str(data,"allowed_ips");
            if(!Settings::validIps(next.allowed)||(next.enabled&&next.digest.empty()))
                return error(req,bh::status::bad_request,"invalid_parameters");
        }else if(target=="/api/billing-admin/activate"){
            Json::Value data;
            if(!parse(req.body(),data)||!data["allowed_ips"].isString())
                return error(req,bh::status::bad_request,"invalid_parameters");
            next.allowed=str(data,"allowed_ips");
            if(!Settings::validIps(next.allowed))
                return error(req,bh::status::bad_request,"invalid_parameters");
            // Never rotate a pre-existing key implicitly.
            if(next.digest.empty()){
                raw=keys::generate();next.digest=keys::sha256(raw);
                if(raw.empty()||next.digest.empty())
                    return error(req,bh::status::service_unavailable,"rng_unavailable");
            }
            next.enabled=true;
        }else if(target=="/api/billing-admin/rotate"){
            raw=keys::generate();next.digest=keys::sha256(raw);
            if(raw.empty()||next.digest.empty())return error(req,bh::status::service_unavailable,"rng_unavailable");
        }else if(target=="/api/billing-admin/revoke"){
            next.digest.clear();next.enabled=false;
        }else return error(req,bh::status::not_found,"not_found");
        if(next.instance.empty())next.instance=keys::generate();
        if(next.instance.empty()||!persist(settingsPath(),next.disk()))
            return error(req,bh::status::service_unavailable,"settings_unavailable");
        settings_=std::move(next);catalogAt_={};
        auto v=settings_.publicView();if(!raw.empty())v["api_key"]=raw; // only on successful rotation
        return response(req,bh::status::ok,v);
    }
private:
    std::filesystem::path settingsPath()const{return dir_/"billing-discovery.json";}
    bool refreshCatalog(){
        auto now=Clock::now();if(catalogAt_!=Clock::time_point{}&&now-catalogAt_<std::chrono::seconds(2))return true;
        Json::Value config,subs;std::error_code ec;bool filtered=false;
        const auto sp=dir_/"dvbstreamer5-subscribers.json";
        if(std::filesystem::exists(sp,ec)){
            if(!readFile(sp,16U*1024U*1024U,subs))return false;
            filtered=flag(subs,"filtering_enabled")||(subs["blocked_ips"].isArray()&&!subs["blocked_ips"].empty());
        }else if(ec)return false;
        if(!readFile(dir_/"dvbstreamer5-config.json",16U*1024U*1024U,config))return false;
        std::vector<Json::Value> rows;if(!catalog(config,filtered,rows))return false;
        catalog_=std::move(rows);catalogAt_=now;return true;
    }
    std::filesystem::path dir_;std::mutex mutex_;Settings settings_;Rate rate_,denied_;
    std::string generation_;std::vector<Json::Value> catalog_;Clock::time_point catalogAt_{};
    const Clock::time_point steadyAnchor_=Clock::now();
    const std::chrono::system_clock::time_point wallAnchor_=std::chrono::system_clock::now();
};
}
