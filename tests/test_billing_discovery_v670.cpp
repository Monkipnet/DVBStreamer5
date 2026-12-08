#include "http/BillingDiscovery.h"
#include <cassert>
#include <iostream>
#include <thread>
#include <atomic>
using namespace dvbstreamer5::billing;
static Request request(const char* target,bh::verb method=bh::verb::get){
    Request r{method,target,11};return r;
}
static Json::Value body(const Response& r){Json::Value v;assert(parse(r.body(),v));return v;}
int main(){
    char tmp[]="/tmp/billing-v670-XXXXXX";assert(::mkdtemp(tmp));
    std::filesystem::path dir(tmp);
    Json::Value config(Json::objectValue);
    config["streams"]=Json::Value(Json::arrayValue);
    config["password"]="SECRET";
    for(const auto* id:{"stream-b","stream-a"}){
        Json::Value s(Json::objectValue);s["id"]=id;s["name"]="Channel";s["tvg_id"]="tv.example";
        s["input_uri"]="srt://secret";s["srt_input_passphrase"]="SECRET";s["output_type"]="hls";
        s["stream_auth_mode"]="on";config["streams"].append(s);
    }
    assert(persist(dir/"dvbstreamer5-config.json",config));
    Module m(dir);
    unsigned reads=0;
    auto provider=[&](bool sessions,Snapshot& s){
        ++reads;s.active={"stream-a"};if(sessions)s.viewers.push_back({"IP-SECRET","stream-a","hls",1,Clock::now()-std::chrono::minutes(1),Clock::now()});
        return true;
    };
    auto r=request("/api/billing/v1/capabilities");
    assert(m.discover(r,"127.0.0.1",provider).result_int()==404&&reads==0);
    auto rotate=request("/api/billing-admin/rotate",bh::verb::post);rotate.set("X-Requested-With","DVBStreamer5");
    assert(m.admin(rotate,"127.0.0.1",false).result_int()==403);
    auto rr=m.admin(rotate,"127.0.0.1",true);assert(rr.result_int()==200);
    auto key=body(rr)["api_key"].asString();assert(keys::isLowerHex(key));
    auto instance=body(rr)["instance_id"].asString();assert(keys::isLowerHex(instance));
    Json::Value saved;assert(readFile(dir/"billing-discovery.json",8192,saved));
    assert(json(saved).find(key)==std::string::npos&&saved["key_sha256"].asString()==keys::sha256(key));
    struct stat st{};assert(::stat((dir/"billing-discovery.json").c_str(),&st)==0&&(st.st_mode&0777)==0600);
    auto enable=request("/api/billing-admin/save",bh::verb::post);enable.set("X-Requested-With","DVBStreamer5");
    enable.body()=R"({"enabled":true,"allowed_ips":"127.0.0.1,::1"})";
    assert(m.admin(enable,"127.0.0.1",true).result_int()==200);
    assert(m.discover(r,"127.0.0.1",provider).result_int()==401);
    r.set("X-API-Key",key);r.set("X-Forwarded-For","127.0.0.1");
    assert(m.discover(r,"192.0.2.1",provider).result_int()==403);
    assert(body(m.discover(r,"127.0.0.1",provider))["instance_id"].asString()==instance);
    r.insert("Authorization","Bearer "+key);assert(m.discover(r,"127.0.0.1",provider).result_int()==401);r.erase(bh::field::authorization);
    r.insert("X-API-Key",key);assert(m.discover(r,"127.0.0.1",provider).result_int()==401);r.erase("X-API-Key");r.set("X-API-Key",key);
    auto call=[&](const std::string& target,bh::verb verb=bh::verb::get){
        auto req=request(target.c_str(),verb);req.set("X-API-Key",key);return m.discover(req,"127.0.0.1",provider);
    };
    assert(call("/api/billing/v1/channels",bh::verb::post).result_int()==405);
    assert(call("/api/billing/v1/channels?limit=0").result_int()==400);
    assert(call("/api/billing/v1/channels?limit=501").result_int()==400);
    assert(call("/api/billing/v1/channels?limit=1&limit=2").result_int()==400);
    assert(call("/api/billing/v1/channels?api_key=secret").result_int()==400);
    assert(call("/api/billing/v1/channels?cursor="+std::string(64,'a')).result_int()==400);
    auto page=call("/api/billing/v1/channels?limit=1");assert(page.result_int()==200);
    assert(page.body().find("SECRET")==std::string::npos&&page.body().find("input_uri")==std::string::npos);
    auto a=body(page);assert(a["channels"].size()==1&&a["channels"][0]["id"]=="stream-a"&&a["channels"][0]["active"].asBool());
    auto b=body(call("/api/billing/v1/channels?limit=1&cursor="+a["next_cursor"].asString()));
    assert(b["channels"][0]["id"]=="stream-b"&&b["next_cursor"].isNull());
    auto sessions=call("/api/billing/v1/sessions");assert(sessions.result_int()==200);
    assert(sessions.body().find("SECRET")==std::string::npos&&sessions.body().find("IP-SECRET")==std::string::npos);
    assert(body(sessions)["sessions"][0]["protocol"]=="hls");
    assert(!keys::inScope("/api/billing/v1/channels","GET"));
    auto admin=request("/api/billing-admin/settings");auto v=body(m.admin(admin,"127.0.0.1",true));
    assert(!v.isMember("key_sha256")&&!v.isMember("api_key"));
    auto wrongIps=enable;wrongIps.body()=R"({"enabled":true,"allowed_ips":"192.0.2.10"})";
    assert(m.admin(wrongIps,"127.0.0.1",true).result_int()==400);
    auto onlyV4=enable;onlyV4.body()=R"({"enabled":true,"allowed_ips":"127.0.0.1"})";
    assert(m.admin(onlyV4,"127.0.0.1",true).result_int()==200);
    assert(m.discover(r,"::1",provider).result_int()==403);
    assert(m.admin(enable,"127.0.0.1",true).result_int()==200);
    // Concurrent snapshot readers fail fast instead of queuing behind locks.
    std::atomic<bool> entered{false},release{false};
    auto slow=[&](bool,Snapshot&){entered=true;while(!release.load())std::this_thread::yield();return true;};
    auto slowReq=request("/api/billing/v1/channels");slowReq.set("X-API-Key",key);
    std::thread worker([&]{assert(m.discover(slowReq,"127.0.0.1",slow).result_int()==200);});
    while(!entered.load())std::this_thread::yield();
    assert(call("/api/billing/v1/channels").result_int()==503);
    release=true;worker.join();
    auto rr2=m.admin(rotate,"127.0.0.1",true);assert(rr2.result_int()==200);
    assert(call("/api/billing/v1/capabilities").result_int()==401);
    key=body(rr2)["api_key"].asString();assert(body(rr2)["instance_id"].asString()==instance);
    Module restarted(dir);auto fresh=request("/api/billing/v1/capabilities");fresh.set("X-API-Key",key);
    assert(body(restarted.discover(fresh,"::1",provider))["instance_id"].asString()==instance);
    auto second=dir/"other";std::filesystem::create_directory(second);Module other(second);
    assert(other.discover(fresh,"127.0.0.1",provider).result_int()==404);
    assert(body(other.admin(rotate,"127.0.0.1",true))["instance_id"].asString()!=instance);
    auto activate=request("/api/billing-admin/activate",bh::verb::post);
    activate.set("X-Requested-With","DVBStreamer5");
    activate.body()=R"({"allowed_ips":"127.0.0.1,::1"})";
    assert(other.admin(activate,"192.0.2.1",true).result_int()==403);
    assert(other.admin(activate,"127.0.0.1",false).result_int()==403);
    auto existing=body(other.admin(activate,"127.0.0.1",true));
    assert(existing["enabled"].asBool()&&!existing.isMember("api_key"));
    auto third=dir/"third";std::filesystem::create_directory(third);Module brandNew(third);
    // V674: authorized LAN panel management; V675: explicit private API allowlist.
    assert(localAdminPeer("10.1.2.3")&&localAdminPeer("172.16.1.2")&&
           localAdminPeer("172.31.255.254")&&localAdminPeer("fd00::2"));
    assert(!localAdminPeer("172.15.1.2")&&!localAdminPeer("172.32.1.2")&&
           !localAdminPeer("172.10.0.1")&&!localAdminPeer("8.8.8.8")&&
           !localAdminPeer("")&&!localAdminPeer("::"));
    assert(brandNew.admin(activate,"192.168.100.14",false).result_int()==403);
    auto noHeader=activate;noHeader.erase("X-Requested-With");
    assert(brandNew.admin(noHeader,"192.168.100.14",true).result_int()==403);
    auto apiAdmin=activate;apiAdmin.set("X-API-Key",key);
    assert(brandNew.admin(apiAdmin,"192.168.100.14",true).result_int()==403);
    assert(brandNew.admin(admin,"192.168.100.14",true).result_int()==200);
    auto activated=body(brandNew.admin(activate,"192.168.100.14",true));
    assert(activated["enabled"].asBool()&&keys::isLowerHex(activated["api_key"].asString()));
    auto newReq=request("/api/billing/v1/capabilities");
    newReq.set("X-API-Key",activated["api_key"].asString());
    assert(brandNew.discover(newReq,"192.168.100.14",provider).result_int()==403);
    assert(brandNew.discover(newReq,"127.0.0.1",provider).result_int()==200);
    Module thirdRestart(third);
    assert(thirdRestart.discover(newReq,"127.0.0.1",provider).result_int()==200);
    assert(!body(brandNew.admin(activate,"127.0.0.1",true)).isMember("api_key"));
    for(const auto* invalid:{"0.0.0.0/0","192.168.0.0/15","172.0.0.0/8",
                             "192.168.100.4/24","10.0.0.0/33","192.0.2.1",
                             "127.0.0.1,bad","::","224.0.0.1"})
        assert(!Settings::validIps(invalid));
    assert(Settings::validIps("127.0.0.1,::1,192.168.100.0/24,10.1.2.3,fd00::2"));
    auto lan=enable;lan.body()=R"({"enabled":true,"allowed_ips":"127.0.0.1,192.168.100.0/24,10.1.2.3"})";
    auto lanSaved=body(brandNew.admin(lan,"192.168.100.14",true));
    assert(!lanSaved["loopback_only"].asBool()&&!lanSaved.isMember("api_key"));
    assert(brandNew.discover(newReq,"192.168.100.14",provider).result_int()==200);
    assert(brandNew.discover(newReq,"::ffff:192.168.100.14",provider).result_int()==200);
    assert(brandNew.discover(newReq,"192.168.101.14",provider).result_int()==403);
    assert(brandNew.discover(newReq,"10.1.2.3",provider).result_int()==200);
    assert(brandNew.discover(newReq,"10.1.2.4",provider).result_int()==403);
    auto noKey=newReq;noKey.erase("X-API-Key");
    assert(brandNew.discover(noKey,"192.168.100.14",provider).result_int()==401);
    auto spoof=newReq;spoof.set("X-Forwarded-For","192.168.100.14");
    assert(brandNew.discover(spoof,"192.168.101.14",provider).result_int()==403);
    Module lanRestart(third);
    assert(lanRestart.discover(newReq,"192.168.100.14",provider).result_int()==200);
    bool limited=false;for(int i=0;i<70;++i)if(call("/api/billing/v1/capabilities").result_int()==429)limited=true;
    assert(limited);
    auto revoke=request("/api/billing-admin/revoke",bh::verb::post);revoke.set("X-Requested-With","DVBStreamer5");
    assert(m.admin(revoke,"127.0.0.1",true).result_int()==200);
    assert(call("/api/billing/v1/capabilities").result_int()==404);
    // Large metadata fixture: byte/row bounds and valid opaque cursors.
    std::vector<Json::Value> large;
    for(unsigned i=0;i<1000;++i){
        Json::Value row(Json::objectValue);row["id"]="id-"+std::to_string(i);
        row["name"]=std::string(256,'x');row["tvg_id"]=std::string(128,'t');
        large.push_back(row);
    }
    Page largePage;largePage.limit=500;Json::Value largeReply;
    assert(paginate(large,"channels","id",key,largePage,largeReply));
    assert(largeReply["channels"].size()==500&&json(largeReply).size()<=kMaxReply);
    largePage.cursor=largeReply["next_cursor"].asString();
    assert(paginate(large,"channels","id",key,largePage,largeReply));
    assert(largeReply["channels"].size()==500&&largeReply["next_cursor"].isNull());
    assert(!safeName("https://user:password@server")&&!safeId("../secret"));
    // Strictly bounded metadata, no provider when off/denied or for capabilities.
    const auto start=Clock::now();const auto before=reads;
    for(int i=0;i<10000;++i)assert(m.discover(fresh,"127.0.0.1",provider).result_int()==404);
    assert(reads==before);
    std::cout<<"V670 disabled path 10000 requests: "<<std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-start).count()<<" ms\n";
    std::filesystem::remove_all(dir);std::cout<<"V670 Billing Discovery: PASS\n";
}
