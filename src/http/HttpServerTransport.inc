#include "media/HardwareCiStream.h"
#include "media/HardwareCiArchive.h"
#include "media/HardwareCiQualification.h"
#include <cctype>
#include <cstdlib>
#include <sys/sendfile.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/time.h>

namespace {
std::string dvbInstanceRoot() {
    const char* raw = std::getenv("DVBSTREAMER5_INSTANCE_ID");
    if (!raw || !*raw) return "/opt/DVBStreamer5";
    const std::string id(raw);
    if (id.empty() || id.size() > 32 ||
        !std::all_of(id.begin(), id.end(), [](unsigned char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                   (c >= '0' && c <= '9') || c == '-' || c == '_';
        })) return "/opt/DVBStreamer5";
    return "/opt/DVBStreamer5-" + id;
}
// Linux zero-copy HLS media transfer. This function is only called after the
// ordinary per-request middleware check and the existing OnDemand guard.
// No URL or token is used to construct a filesystem path here.
bool sendHlsFileZeroCopy(tcp::socket& socket,const std::filesystem::path& path,
                         const http::response<http::string_body>& response,
                         unsigned version,bool keepAlive){
    const int source=::open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW);
    if(source<0)return false;
    struct stat info{};
    if(::fstat(source,&info)<0||!S_ISREG(info.st_mode)||
       info.st_size<0||info.st_size>static_cast<off_t>(256U*1024U*1024U)){
        ::close(source);return false;
    }
    http::response<http::empty_body> headers{response.result(),version};
    for(const auto& field:response.base())
        headers.set(field.name(),field.value());
    headers.content_length(static_cast<std::uint64_t>(info.st_size));
    headers.keep_alive(keepAlive);
    struct timeval sendLimit{2,0};
    ::setsockopt(socket.native_handle(),SOL_SOCKET,SO_SNDTIMEO,
                 &sendLimit,sizeof(sendLimit));
    try{
        http::response_serializer<http::empty_body> writer{headers};
        http::write_header(socket,writer);
    }catch(...){::close(source);return false;}
    off_t offset=0;
    while(offset<info.st_size){
        const auto sent=::sendfile(socket.native_handle(),source,&offset,
            static_cast<std::size_t>(info.st_size-offset));
        if(sent>0)continue;
        if(sent<0&&errno==EINTR)continue;
        ::close(source);return false;
    }
    ::close(source);
    return true;
}
} // namespace

HttpServer::HttpServer(boost::asio::io_context& ioc, ConfigManager& cfg, StreamManager& sm)
    : ioContext(ioc), sessionPool(kHttpSessionWorkers), qualityHistoryTimer(ioc),
      configManager(cfg), streamManager(sm), billingDiscovery_(cfg.configDirectory()),
      streamAuthApiKeyDigest_(cfg.config.streamAuthApiKeySha256),
      streamAuthApiAllowedIps_(cfg.config.streamAuthApiAllowedIps) {
    trustLocalProxyIp_.store(cfg.config.trustLocalProxyRealIp,std::memory_order_relaxed);
    std::cerr << "HTTP worker pool 202.47: workers=" << kHttpSessionWorkers
              << " max_queued=" << kMaxQueuedHttpSessions
              << " thread_per_request=off" << std::endl;
}

bool HttpServer::start() {
    if (!bindHttpPorts(configuredHttpPorts())) return false;

    // V10.8.115: quality history belongs to the server, not to the browser.
    // Restore persisted samples, record immediately, then continue every
    // 30 seconds even when no Web UI client is connected.
    if (!qualitySamplerStarted) {
        resetSystemLoadHistoryOnStartup();
        loadQualityHistoryFromDisk();
        recordAllQualitySamples();
        qualityLastPersist = 0;
        qualitySamplerStarted = true;
        scheduleQualitySampler();
    }
    return true;
}

void HttpServer::doAccept(std::shared_ptr<tcp::acceptor> listener, int port, uint64_t generation) {
    if (!listener || !listener->is_open()) {
        return;
    }

    listener->async_accept([this, listener, port, generation](boost::system::error_code ec, tcp::socket socket) {
        if (generation != acceptGeneration.load()) {
            return;
        }
        if (!ec) {
            const uint32_t queued = queuedHttpSessions.fetch_add(1, std::memory_order_relaxed) + 1;
            if (queued > kMaxQueuedHttpSessions) {
                queuedHttpSessions.fetch_sub(1, std::memory_order_relaxed);
                std::cerr << "HTTP worker pool overload: queued=" << queued
                          << " limit=" << kMaxQueuedHttpSessions << std::endl;
                boost::system::error_code closeEc;
                socket.close(closeEc);
            } else {
                try {
                    boost::asio::post(sessionPool,
                        [this, socket = std::move(socket)]() mutable {
                            struct PendingGuard {
                                std::atomic<uint32_t>& counter;
                                ~PendingGuard() { counter.fetch_sub(1, std::memory_order_relaxed); }
                            } guard{queuedHttpSessions};
                            handleSession(std::move(socket));
                        });
                } catch (const std::exception& ex) {
                    queuedHttpSessions.fetch_sub(1, std::memory_order_relaxed);
                    std::cerr << "HTTP session enqueue failed: " << ex.what() << std::endl;
                    boost::system::error_code closeEc;
                    socket.close(closeEc);
                }
            }
        } else if (ec != boost::asio::error::operation_aborted) {
            std::cerr << "HTTP accept failed on port " << port << ": " << ec.message() << std::endl;
        }
        if (listener->is_open()) {
            doAccept(listener, port, generation);
        }
    });
}

namespace {
// Parse only an exact cookie name, not an accidental substring in another key.
std::string panelCookieValue(const http::request<http::string_body>& req,
                             const std::string& name) {
    const auto field = req.find(http::field::cookie);
    if (field == req.end()) return {};
    std::istringstream cookies(std::string(field->value()));
    std::string token;
    while (std::getline(cookies, token, ';')) {
        boost::algorithm::trim(token);
        const auto equal = token.find('=');
        if (equal != std::string::npos && token.substr(0, equal) == name)
            return token.substr(equal + 1U);
    }
    return {};
}
} // namespace

void HttpServer::handleSession(tcp::socket socket) {
    handleSession(std::move(socket),std::make_shared<boost::beast::flat_buffer>(),0);
}

// HTTP/HLS requests still pass through the existing auth/session logic.
// Between keep-alive requests the TCP socket waits asynchronously in
// io_context, not in any of the 24 synchronous HTTP request workers.
void HttpServer::scheduleHlsKeepAlive(
    tcp::socket socket,std::shared_ptr<boost::beast::flat_buffer> buffered,
    unsigned requests) {
    if(!socket.is_open())return;
    auto live=std::make_shared<tcp::socket>(std::move(socket));
    auto timer=std::make_shared<boost::asio::steady_timer>(ioContext);
    auto done=std::make_shared<std::atomic<bool>>(false);
    auto resume=[this,live,buffered,requests,timer,done]() mutable {
        if(done->exchange(true,std::memory_order_acq_rel))return;
        boost::system::error_code ignored;
        timer->cancel();
        try {
            boost::asio::post(sessionPool,[this,live,buffered,requests]() mutable {
                handleSession(std::move(*live),buffered,requests);
            });
        } catch(...) {
            live->close(ignored);
        }
    };
    // A client may pipeline HLS requests; buffered data is already readable.
    if(buffered && buffered->size()>0){resume();return;}
    timer->expires_after(std::chrono::seconds(2));
    timer->async_wait([live,done](const boost::system::error_code& ec) {
        if(ec || done->exchange(true,std::memory_order_acq_rel))return;
        boost::system::error_code ignored;
        live->close(ignored);
    });
    live->async_wait(tcp::socket::wait_read,
        [resume,live,timer,done](const boost::system::error_code& ec) mutable {
            if(ec){
                if(!done->exchange(true,std::memory_order_acq_rel)){
                    boost::system::error_code ignored;
                    timer->cancel();
                    live->close(ignored);
                }
                return;
            }
            resume();
        });
}

void HttpServer::handleSession(
    tcp::socket socket,std::shared_ptr<boost::beast::flat_buffer> buffered,
    unsigned hlsRequests) {
    // Protect all workers, including first-time connections, from slow
    // headers and drip-fed bodies. Use both a per-read and an absolute timeout.
    struct timeval receiveTimeout{hlsRequests>0 ? 1L : 2L,0};
    ::setsockopt(socket.native_handle(),SOL_SOCKET,SO_RCVTIMEO,
                 &receiveTimeout,sizeof(receiveTimeout));
    try {
        http::request_parser<http::string_body> parser;
        parser.header_limit(16U*1024U);
        parser.body_limit(512ULL*1024ULL*1024ULL); // provisional ceiling, not allocated
        parser.eager(false);
        const auto started=std::chrono::steady_clock::now();
        while(!parser.is_header_done()){
            if(std::chrono::steady_clock::now()-started>std::chrono::seconds(8))
                throw std::runtime_error("HTTP header deadline exceeded");
            http::read_some(socket,*buffered,parser);
        }
        const std::string requestPath(parser.get().target());
        const std::string requestMethod=std::string(parser.get().method_string());
        // Reserved discovery namespace: independent read-only credential.
        // Respond from headers, before panel/legacy auth or body allocation.
        if(dvbstreamer5::billing::discoveryPath(requestPath)){
            boost::system::error_code ec;
            auto endpoint=socket.remote_endpoint(ec);
            auto reply=billingDiscovery_.discover(parser.get(),ec?std::string{}:endpoint.address().to_string(),
                [this](bool sessions,dvbstreamer5::billing::Snapshot& snapshot){
                    return streamManager.billingDiscoverySnapshot(sessions,snapshot);
                });
            http::write(socket,reply);return;
        }
        const bool authenticatedHeader =
            isPanelSessionAuthorized(parser.get()) || isAuthorized(parser.get());
        const bool largePrivilegedUpload =
            requestMethod=="POST" &&
            (requestPath.rfind("/api/upload-backup-file",0)==0 ||
             requestPath=="/api/config/import" ||
             requestPath=="/api/tile-clipboard/paste" ||
             requestPath=="/api/tickers/import-docx" ||
             requestPath=="/api/graphics/save" ||
             requestPath=="/api/graphics/import-gif");
        // Rate-limit Basic Auth attempts even when a large upload is
        // rejected before its body is read.
        if(largePrivilegedUpload){
            const auto authField=parser.get().find(http::field::authorization);
            if(authField!=parser.get().end() &&
               boost::algorithm::istarts_with(
                   std::string(authField->value()),"Basic ")){
                const auto ip=clientIpForRequest(socket,parser.get());
                if(ip.empty() || !panelLoginThrottle_.allowed(ip)){
                    http::response<http::string_body> limited{
                        http::status::too_many_requests,parser.get().version()};
                    limited.set(http::field::retry_after,"300");
                    limited.body()=R"({"error":"Login rate limit exceeded"})";
                    limited.prepare_payload();
                    http::write(socket,limited);
                    return;
                }
                panelLoginThrottle_.record(ip,authenticatedHeader);
            }
        }
        if(largePrivilegedUpload && !authenticatedHeader){
            http::response<http::string_body> denied{
                http::status::unauthorized,parser.get().version()};
            denied.set(http::field::content_type,"application/json");
            denied.body()=R"({"error":"Authentication required before upload"})";
            denied.prepare_payload();
            http::write(socket,denied);
            return;
        }
        const auto maxBody=dvbstreamer5::http_security::maxRequestBodyBytes(
            requestPath,requestMethod,authenticatedHeader);
        parser.body_limit(maxBody);
        parser.eager(true);
        const auto bodyDeadline=started+std::chrono::seconds(
            requestPath.rfind("/api/upload-backup-file",0)==0 ? 300 :
            (largePrivilegedUpload ? 60 : 15));
        while(!parser.is_done()){
            if(std::chrono::steady_clock::now()>bodyDeadline)
                throw std::runtime_error("HTTP body deadline exceeded");
            http::read_some(socket,*buffered,parser);
        }
        http::request<http::string_body> req = parser.release();
        http::response<http::string_body> res{http::status::ok, req.version()};
        res.set(http::field::server, "DVBStreamer5");
        res.set(http::field::content_type, "text/html; charset=UTF-8");
        res.set(http::field::cache_control, "no-store");
        res.set(http::field::pragma, "no-cache");
        res.set("X-Content-Type-Options","nosniff");
        res.set("Referrer-Policy","no-referrer");
        res.set("X-Frame-Options","SAMEORIGIN");
        // One accepted socket is handled for exactly one HTTP request in this
        // implementation. Advertising keep-alive while closing the socket after
        // the response makes HLS clients reuse a connection that no longer has a
        // request loop and can stall playlist/segment fetching after a few seconds.
        res.keep_alive(false);
        bool hlsKeepAlive=false;

        const std::string target(req.target());
        // Reject browser cross-site writes before any privileged API dispatch.
        // Keep CLI HTTP Basic clients without browser Origin compatible.
        if(req.method()==http::verb::post &&
           target!="/api/panel/login" && requiresAuthentication(target) &&
           (isPanelSessionAuthorized(req)||isAuthorized(req))){
            const auto headerText=[&req](const char* name)->std::string{
                const auto field=req.find(name);
                return field==req.end()?std::string{}:std::string(field->value());
            };
            if(!dvbstreamer5::http_security::allowStateChangingBrowserRequest(
                   headerText("Origin"),headerText("Host"),
                   headerText("Sec-Fetch-Site"),headerText("X-Requested-With"),
                   isPanelSessionAuthorized(req))){
                res.result(http::status::forbidden);
                res.set(http::field::content_type,"application/json");
                res.body()=R"({"error":"Cross-site state-changing request rejected"})";
                res.content_length(res.body().size());
                http::write(socket,res);
                return;
            }
        }
        // Independent API identity: never accept session-management keys for
        // admin/UI/config/restart routes. A forged X-Forwarded-For is ignored:
        // peer IP comes exclusively from the connected TCP socket.
        std::string apiToken;
        bool apiKeyAttempt=false;
        const auto keyHeader=req.find("X-API-Key");
        if(keyHeader!=req.end()){
            apiKeyAttempt=true;
            apiToken=std::string(keyHeader->value());
        }
        const auto authorization=req.find(http::field::authorization);
        if(authorization!=req.end()){
            const std::string raw=std::string(authorization->value());
            if(raw.rfind("Bearer ",0)==0){
                const auto candidate=raw.substr(7);
                bool known=false;
                {
                    std::lock_guard<std::mutex> lock(streamAuthApiKeyMutex_);
                    known=dvbstreamer5::stream_auth::api_key::matches(
                        streamAuthApiKeyDigest_,candidate);
                }
                if(target.rfind("/api/",0)==0 || known){
                    if(apiKeyAttempt)apiToken.clear(); // ambiguous credentials deny
                    else apiToken=candidate;
                    apiKeyAttempt=true;
                }
            }
        }
        bool apiKeyGranted=false;
        if(apiKeyAttempt){
            const std::string effectiveIp=clientIpForRequest(socket,req);
            const auto method=req.method()==http::verb::get?"GET":
                              req.method()==http::verb::post?"POST":"OTHER";
            const bool inScope=dvbstreamer5::stream_auth::api_key::inScope(
                target,method);
            {
                std::lock_guard<std::mutex> lock(streamAuthApiKeyMutex_);
                apiKeyGranted=inScope && !effectiveIp.empty() &&
                    dvbstreamer5::stream_auth::api_key::authorize(
                        streamAuthApiKeyDigest_,streamAuthApiAllowedIps_,apiToken,
                        effectiveIp);
            }
            if(!apiKeyGranted){
                res.result(http::status::forbidden);
                res.set(http::field::content_type,"application/json");
                res.body()=R"({"error":"Session API key forbidden"})";
                res.content_length(res.body().size());
                http::write(socket,res);
                return;
            }
        }

        // A logout guard cookie blocks the browser's cached Basic credentials.
        // Logout affects control-panel authentication only; IPTV media and
        // public playlists remain governed by their existing access rules.
        const bool loggedOut =
            panelCookieValue(req, "dvbstreamer5_panel_logged_out") == "1";
        if (target == "/logout" && req.method() == http::verb::get) {
            res.set(http::field::content_type, "text/html; charset=UTF-8");
            res.set(http::field::cache_control, "no-store");
            res.set("Content-Security-Policy",
                    "default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; connect-src 'self'");
            res.body() = R"LOGOUT(<!doctype html><html lang="ru"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>DVBStreamer5 — Logout</title><style>
body{margin:0;min-height:100vh;display:grid;place-items:center;background:#10141c;color:#e7edf8;font:14px system-ui,Arial,sans-serif}
main{width:min(370px,calc(100% - 40px));padding:28px;background:#171f2b;border:1px solid #344255;border-radius:16px}
h1{font-size:20px;margin:0 0 8px}p{color:#acbbca}label{display:block;margin:14px 0 5px}
input{box-sizing:border-box;width:100%;padding:11px;background:#0e1723;color:#fff;border:1px solid #435168;border-radius:8px}
button{margin-top:18px;padding:11px;width:100%;border:0;border-radius:8px;background:#267bd7;color:#fff;cursor:pointer}
#error{color:#ffafa9;min-height:1em}
</style></head><body><main><h1>DVBStreamer5</h1><p id="hint">Вы вышли из панели. Войдите снова.</p>
<form id="loginForm"><label id="userLabel" for="login">Логин</label><input id="login" autocomplete="username" required>
<label id="passLabel" for="password">Пароль</label><input id="password" type="password" autocomplete="current-password" required>
<button id="submit" type="submit">Войти</button><p id="error" role="alert"></p></form></main>
<script>
const lang=localStorage.getItem('dvbstreamer5-language')||'ru';
const words={ru:['Вы вышли из панели. Войдите снова.','Логин','Пароль','Войти','Неверный логин или пароль.'],
en:['You have signed out. Sign in again.','Username','Password','Sign in','Invalid username or password.'],
hr:['Odjavili ste se. Prijavite se ponovno.','Korisničko ime','Lozinka','Prijava','Neispravno korisničko ime ili lozinka.']}[lang]||
['You have signed out. Sign in again.','Username','Password','Sign in','Invalid username or password.'];
['hint','userLabel','passLabel','submit'].forEach((id,i)=>document.getElementById(id).textContent=words[i]);
document.getElementById('loginForm').addEventListener('submit',async event=>{
 event.preventDefault();
 const button=document.getElementById('submit');button.disabled=true;
 const error=document.getElementById('error');error.textContent='';
 try{
  const response=await fetch('/api/panel/login',{method:'POST',credentials:'same-origin',
   headers:{'Content-Type':'application/json'},
   body:JSON.stringify({login:document.getElementById('login').value,password:document.getElementById('password').value})});
  if(!response.ok)throw Error(words[4]);
  window.location.replace('/');
 }catch(e){error.textContent=e.message||words[4];button.disabled=false;}
});
</script></body></html>)LOGOUT";
            res.content_length(res.body().size());
            http::write(socket, res);
            return;
        }
        if (target == "/api/panel/login") {
            res.set(http::field::content_type, "application/json");
            const std::string loginIp=clientIpForRequest(socket,req);
            if(loginIp.empty() || !panelLoginThrottle_.allowed(loginIp)){
                res.result(http::status::too_many_requests);
                res.set(http::field::retry_after,"300");
                res.body()=R"({"error":"Login rate limit exceeded"})";
                res.content_length(res.body().size());
                http::write(socket,res);
                return;
            }
            bool authenticated = false;
            if (req.method() == http::verb::post && req.body().size() <= 4096U) {
                Json::Value body;
                Json::CharReaderBuilder reader;
                std::istringstream input(req.body());
                std::string parseErrors;
                if (Json::parseFromStream(reader, input, &body, &parseErrors) &&
                    body.isObject() && body["login"].isString() &&
                    body["password"].isString()) {
                    authenticated =
                        constantTimeEquals(body["login"].asString(), configManager.config.login) &&
                        constantTimeEquals(body["password"].asString(), configManager.config.password);
                }
            }
            panelLoginThrottle_.record(loginIp,authenticated);
            if (authenticated) {
                const std::string token = createPanelSession();
                if (token.empty()) {
                    res.result(http::status::service_unavailable);
                    res.body() = R"({"error":"Unable to create login session"})";
                } else {
                    res.insert(http::field::set_cookie,
                        "dvbstreamer5_panel_logged_out=; Path=/; Max-Age=0; HttpOnly; SameSite=Lax");
                    res.insert(http::field::set_cookie,
                        "dvbstreamer5_panel_session=" + token +
                        "; Path=/; Max-Age=43200; HttpOnly; SameSite=Strict" +
                        (([&]{
                            boost::system::error_code epEc;
                            const auto peer=socket.remote_endpoint(epEc);
                            const auto proto=req.find("X-Forwarded-Proto");
                            return !epEc && peer.address().is_loopback() &&
                                   proto!=req.end() && proto->value()=="https";
                          }()) ? "; Secure" : ""));
                    res.body() = R"({"result":"ok"})";
                }
            } else {
                res.result(http::status::unauthorized);
                res.body() = R"({"error":"Invalid credentials"})";
            }
            res.content_length(res.body().size());
            http::write(socket, res);
            return;
        }
        // V536: the only machine-to-machine endpoint. A dedicated random token
        // grants read-only channel inventory, never admin APIs or stream control.
        // It intentionally does not accept browser sessions or middleware keys.
        if (target == "/api/cluster/node") {
            res.set(http::field::content_type,"application/json");
            const auto key=req.find("X-DVBStreamer5-Cluster-Key");
            if(req.method()!=http::verb::get || apiKeyAttempt ||
               key==req.end() || !clusterTokenAuthorized(std::string(key->value()))) {
                res.result(http::status::forbidden);
                res.body()=R"({"error":"Cluster node access denied"})";
            }else{
                res.body()=clusterNodeSnapshot();
            }
            res.content_length(res.body().size());
            http::write(socket,res);
            return;
        }
        // V537: opt-in public viewer entrypoint, never a substitute for
        // subscriber / external middleware authorization. Direct media paths
        // keep their original behavior and authentication.
        std::string clusterWatchId;
        bool clusterWatchHls=false;
        if((req.method()==http::verb::get || req.method()==http::verb::head) &&
           dvbstreamer5::cluster::routing::parseWatch(
               target,clusterWatchId,clusterWatchHls)){
            res.set(http::field::content_type,"text/plain; charset=UTF-8");
            res.set(http::field::cache_control,"no-store");
            if(!clusterViewerAllowed(socket,req,clusterWatchId,clusterWatchHls)){
                res.result(http::status::forbidden);
                res.body()="Cluster viewer authorization denied";
            }else{
                const auto key=clientIpForRequest(socket,req);
                const auto choice=clusterChooseStream(clusterWatchId,clusterWatchHls,key);
                if(choice.get("result","").asString()=="ok"){
                    // Redirect to a direct media URL, NOT /cluster/watch/. No
                    // cluster key or admin token is ever sent to the viewer.
                    std::string location=choice.get("url","").asString();
                    const auto q=target.find('?');
                    if(q!=std::string::npos && target.size()-q<2048U &&
                       target.find_first_of("\r\n",q)==std::string::npos)
                        location+=(location.find('?')==std::string::npos?"?":"&")+
                            target.substr(q+1);
                    res.result(http::status::temporary_redirect);
                    res.set(http::field::location,location);
                }else{
                    res.result(http::status::service_unavailable);
                    res.body()="No healthy cluster output";
                }
            }
            res.content_length(res.body().size());
            http::write(socket,res);
            return;
        }
        const bool panelProtected = requiresAuthentication(target);
        if (loggedOut && panelProtected && !apiKeyGranted) {
            if (req.method() == http::verb::get && target == "/") {
                res.result(http::status::see_other);
                res.set(http::field::location, "/logout");
            } else {
                // 403 (not 401): never trigger cached Basic Auth popup on logout.
                res.result(http::status::forbidden);
                res.set(http::field::content_type, "application/json");
                res.body() = R"({"error":"Panel session logged out"})";
            }
            res.content_length(res.body().size());
            http::write(socket, res);
            return;
        }
        // HTTP Basic is still supported for older administrators; protect it
        // with the same per-client throttle as JSON login.
        const bool basicAttempt=panelProtected &&
            authorization!=req.end() &&
            boost::algorithm::istarts_with(
                std::string(authorization->value()),"Basic ");
        const std::string basicIp=basicAttempt?clientIpForRequest(socket,req):std::string{};
        if(basicAttempt){
            if(basicIp.empty() || !panelLoginThrottle_.allowed(basicIp)){
                res.result(http::status::too_many_requests);
                res.set(http::field::retry_after,"300");
                res.set(http::field::content_type,"application/json");
                res.body()=R"({"error":"HTTP Basic login rate limit exceeded"})";
                res.content_length(res.body().size());
                http::write(socket,res);
                return;
            }
            panelLoginThrottle_.record(basicIp,isAuthorized(req));
        }
        if (panelProtected && !apiKeyGranted && !isAuthorized(req) &&
            !isPanelSessionAuthorized(req)) {
            writeUnauthorized(res);
            res.content_length(res.body().size());
            http::write(socket, res);
            return;
        }
        if(dvbstreamer5::billing::adminPath(target)){
            boost::system::error_code ec;auto endpoint=socket.remote_endpoint(ec);
            auto reply=billingDiscovery_.admin(req,ec?std::string{}:endpoint.address().to_string(),
                !apiKeyAttempt&&(isAuthorized(req)||isPanelSessionAuthorized(req)));
            http::write(socket,reply);return;
        }
        // V638: lightweight saved CAM settings, independent of state polling
        // and live backend locks. This route is after panel authentication.
        if (target == "/api/cam-client-settings" && req.method()==http::verb::get) {
            res.set(http::field::content_type,"application/json; charset=UTF-8");
            res.set(http::field::cache_control,"no-store, private");
            Json::Value reply(Json::objectValue), clients;
            if (configManager.savedCamClientsSnapshot(clients)) {
                reply["result"]="ok";
                reply["cam_clients"]=std::move(clients);
            } else {
                res.result(http::status::service_unavailable);
                reply["result"]="error";
                reply["error"]="cam_settings_unavailable";
            }
            Json::StreamWriterBuilder writer;
            res.body()=Json::writeString(writer,reply);
            res.content_length(res.body().size());
            http::write(socket,res);
            return;
        }
        // V383: independent metadata-only auth settings. Existing streaming
        // workers and output sessions are NOT restarted on save.
        if (target == "/api/stream-auth" && req.method()==http::verb::get) {
            Json::Value data(Json::objectValue);
            data["enabled"]=configManager.config.streamAuthBackendEnabled;
            data["backend_url"]=configManager.config.streamAuthBackendUrl;
            data["timeout_ms"]=configManager.config.streamAuthBackendTimeoutMs;
            data["recheck_minutes"]=configManager.config.streamAuthRecheckMinutes;
            data["end_url"]=configManager.config.streamAuthEndUrl;
            data["ip_filter_effective"]=!configManager.config.streamAuthBackendEnabled;
            data["failure_policy"]="deny";
            data["protocols"]="http,hls,srt";
            {
                std::lock_guard<std::mutex> guard(streamAuthApiKeyMutex_);
                data["api_key_configured"]=!streamAuthApiKeyDigest_.empty();
                data["api_allowed_ips"]=streamAuthApiAllowedIps_;
            }
            Json::StreamWriterBuilder writer;
            res.set(http::field::content_type,"application/json; charset=UTF-8");
            res.body()=Json::writeString(writer,data);
            res.content_length(res.body().size());
            http::write(socket,res);
            return;
        }
        if (target == "/api/stream-auth/save" && req.method()==http::verb::post) {
            res.set(http::field::content_type,"application/json; charset=UTF-8");
            Json::Value reply(Json::objectValue),data;
            Json::CharReaderBuilder reader;
            std::string errors;
            std::istringstream payload(req.body());
            if (req.body().size()>8192 ||
                !Json::parseFromStream(reader,payload,&data,&errors) ||
                !data.isObject() || !data["enabled"].isBool() ||
                !data["backend_url"].isString()) {
                res.result(http::status::bad_request);
                reply["error"]="Invalid stream authentication settings";
            } else {
                const bool enabled=data["enabled"].asBool();
                const std::string url=data["backend_url"].asString();
                const int timeout=std::clamp(data.get("timeout_ms",1200).asInt(),100,3000);
                const int recheck=std::clamp(data.get("recheck_minutes",5).asInt(),1,60);
                const std::string endUrl=data.get("end_url","").asString();
                const std::string allowedIps=data.get("api_allowed_ips",
                    configManager.config.streamAuthApiAllowedIps).asString();
                const bool updateApiIps=data.isMember("api_allowed_ips");
                const auto requestedWith=req.find("X-Requested-With");
                const bool trustedSettingsUpdate=!updateApiIps ||
                    (requestedWith!=req.end() && 
                     requestedWith->value()=="DVBStreamer5");
                const auto validUrl=[](const std::string& value){
                    return value.size()<=2048 &&
                       value.find_first_of("\r\n#")==std::string::npos &&
                       (value.empty()||value.rfind("https://",0)==0||
                        value.rfind("http://",0)==0);
                };
                if (!trustedSettingsUpdate){
                    res.result(http::status::forbidden);
                    reply["error"]="Same-origin settings request required";
                } else if (!validUrl(url) || !validUrl(endUrl) || (enabled && url.empty()) ||
                           (updateApiIps &&
                            !dvbstreamer5::stream_auth::api_key::validAllowedIps(allowedIps))) {
                    res.result(http::status::bad_request);
                    reply["error"]="Invalid middleware URL or session API IP allowlist";
                } else {
                    const bool oldEnabled=configManager.config.streamAuthBackendEnabled;
                    const std::string oldUrl=configManager.config.streamAuthBackendUrl;
                    const int oldTimeout=configManager.config.streamAuthBackendTimeoutMs;
                    const int oldRecheck=configManager.config.streamAuthRecheckMinutes;
                    const auto oldEnd=configManager.config.streamAuthEndUrl;
                    const auto oldAllowed=configManager.config.streamAuthApiAllowedIps;
                    configManager.config.streamAuthBackendEnabled=enabled;
                    configManager.config.streamAuthBackendUrl=url;
                    configManager.config.streamAuthBackendTimeoutMs=timeout;
                    configManager.config.streamAuthRecheckMinutes=recheck;
                    configManager.config.streamAuthEndUrl=endUrl;
                    if(updateApiIps)
                        configManager.config.streamAuthApiAllowedIps=allowedIps;
                    if (!configManager.save()) {
                        configManager.config.streamAuthBackendEnabled=oldEnabled;
                        configManager.config.streamAuthBackendUrl=oldUrl;
                        configManager.config.streamAuthBackendTimeoutMs=oldTimeout;
                        configManager.config.streamAuthRecheckMinutes=oldRecheck;
                        configManager.config.streamAuthEndUrl=oldEnd;
                        configManager.config.streamAuthApiAllowedIps=oldAllowed;
                        res.result(http::status::internal_server_error);
                        reply["error"]="Failed to save stream authentication";
                    } else {
                        if(updateApiIps){
                            std::lock_guard<std::mutex> lock(streamAuthApiKeyMutex_);
                            streamAuthApiAllowedIps_=allowedIps;
                        }
                        reply["result"]="ok";
                        reply["enabled"]=enabled;
                        reply["ip_filter_effective"]=!enabled;
                        reply["failure_policy"]="deny";
                    }
                }
            }
            Json::StreamWriterBuilder writer;
            res.body()=Json::writeString(writer,reply);
            res.content_length(res.body().size());
            http::write(socket,res);
            return;
        }
        // Only an authenticated control-panel administrator can rotate the
        // 256-bit credential; a session-scoped API key cannot call this route.
        if(target=="/api/stream-auth/api-key/rotate" &&
           req.method()==http::verb::post){
            const auto requestedWith=req.find("X-Requested-With");
            Json::Value response(Json::objectValue);
            res.set(http::field::content_type,"application/json; charset=UTF-8");
            res.set(http::field::cache_control,"no-store");
            if(requestedWith==req.end()||
               requestedWith->value()!="DVBStreamer5"||
               req.body().size()>64U){
                res.result(http::status::forbidden);
                response["error"]="Same-origin admin request required";
            }else{
                const auto raw=dvbstreamer5::stream_auth::api_key::generate();
                const auto digest=dvbstreamer5::stream_auth::api_key::sha256(raw);
                if(raw.empty()||digest.empty()){
                    res.result(http::status::service_unavailable);
                    response["error"]="Secure random generator unavailable";
                }else{
                    std::lock_guard<std::mutex> lock(streamAuthApiKeyMutex_);
                    const auto old=configManager.config.streamAuthApiKeySha256;
                    configManager.config.streamAuthApiKeySha256=digest;
                    if(!configManager.save()){
                        configManager.config.streamAuthApiKeySha256=old;
                        res.result(http::status::internal_server_error);
                        response["error"]="Could not persist API key";
                    }else{
                        streamAuthApiKeyDigest_=digest;
                        response["result"]="ok";
                        response["api_key"]=raw; // shown exactly once
                    }
                }
            }
            Json::StreamWriterBuilder writer;
            res.body()=Json::writeString(writer,response);
            res.content_length(res.body().size());
            http::write(socket,res);
            return;
        }
        // Admin-only viewer management, or least-privilege API key.
        // Never return viewer token/credentials.
        if(target=="/api/stream-auth/sessions" && req.method()==http::verb::get){
            Json::Value data(Json::objectValue);
            data["result"]="ok";
            const bool includeBackendId=dvbstreamer5::stream_auth::api_key::backendIdVisible(
                configManager.config.streamAuthBackendEnabled,
                configManager.config.streamAuthApiKeySha256);
            data["sessions"]=dvbstreamer5::stream_auth::SessionRegistry::instance().listing(includeBackendId);
            Json::StreamWriterBuilder writer;
            res.set(http::field::content_type,"application/json; charset=UTF-8");
            res.body()=Json::writeString(writer,data);
            res.content_length(res.body().size());http::write(socket,res);return;
        }
        if(target=="/api/stream-auth/sessions/disconnect" &&
           req.method()==http::verb::post){
            Json::Value payload,reply(Json::objectValue);
            Json::CharReaderBuilder reader;std::string errors;
            std::istringstream body(req.body());
            if(req.body().size()>4096 ||
               !Json::parseFromStream(reader,body,&payload,&errors) ||
               !payload.isObject() || !payload["session_id"].isString() ||
               payload["session_id"].asString().size()>128){
                res.result(http::status::bad_request);
                reply["error"]="Invalid session ID";
            }else{
                const std::string sid=payload["session_id"].asString();
                const bool revoked=
                    dvbstreamer5::stream_auth::SessionRegistry::instance().revoke(sid);
                reply["result"]=revoked?"ok":"not_found";
                reply["http_disconnected"]=Json::UInt64(
                    revoked?streamManager.disconnectAuthSession(sid):0);
                if(!revoked)res.result(http::status::not_found);
            }
            Json::StreamWriterBuilder writer;
            res.set(http::field::content_type,"application/json; charset=UTF-8");
            res.body()=Json::writeString(writer,reply);
            res.content_length(res.body().size());http::write(socket,res);return;
        }
        if (target == "/api/panel/logout") {
            res.set(http::field::content_type, "application/json");
            const auto requestedWith = req.find("X-Requested-With");
            if (req.method() == http::verb::post &&
                requestedWith != req.end() &&
                requestedWith->value() == "DVBStreamer5") {
                revokePanelSession(req);
                res.insert(http::field::set_cookie,
                    "dvbstreamer5_panel_session=; Path=/; Max-Age=0; HttpOnly; SameSite=Lax");
                res.insert(http::field::set_cookie,
                    "dvbstreamer5_panel_logged_out=1; Path=/; Max-Age=2592000; HttpOnly; SameSite=Lax");
                res.body() = R"({"result":"ok"})";
            } else {
                res.result(http::status::method_not_allowed);
                res.body() = R"({"error":"POST required"})";
            }
            res.content_length(res.body().size());
            http::write(socket, res);
            return;
        }

        if (req.method() == http::verb::head) {
            // IPTV clients probe EPG/playlists with HEAD; do not synthesize
            // the potentially large XMLTV document for a header-only request.
            if (target == "/epg.xml" || target == "/epg.xml.gz" ||
                target == "/playlist.m3u") {
                res.set(http::field::content_type,
                    target == "/playlist.m3u" ? "audio/x-mpegurl; charset=UTF-8" :
                    (target == "/epg.xml.gz" ? "application/gzip" :
                     "application/xml; charset=UTF-8"));
#ifndef DVBSTREAMER5_HAVE_EPG_ZLIB
                if (target == "/epg.xml.gz")
                    res.result(http::status::not_implemented);
#endif
                res.set("Access-Control-Allow-Origin", "*");
                http::write(socket, res);
                return;
            }
            // Strict URL receivers (including NetUP Stream Processor) may probe
            // HTTP Progressive/HLS URLs with HEAD before opening the media GET.
            // Answer those probes without creating a playback session.
            std::string privateHlsId, privateHlsName;
            if (resolvePrivatePreviewHlsTarget(target, privateHlsId, privateHlsName)) {
                // Panel authentication has already been required above.
                const auto* cfg = findStreamConfigById(
                    configManager.config.streams, privateHlsId);
                if (!cfg || !hasOutputType(*cfg, "hls")) {
                    res.result(http::status::not_found);
                } else {
                    const auto file = hlsStorageDirectory(*cfg) / privateHlsName;
                    std::error_code ec;
                    if (!std::filesystem::is_regular_file(file, ec) || ec) {
                        res.result(http::status::not_found);
                    } else {
                        const auto ext = file.extension().string();
                        res.set(http::field::content_type,
                            ext == ".m3u8" ? "application/vnd.apple.mpegurl" :
                            ext == ".m4s" ? "video/iso.segment" :
                            ext == ".mp4" ? "video/mp4" :
                            ext == ".bin" ? "application/octet-stream" :
                            "video/MP2T");
                        res.set(http::field::cache_control, "no-store");
                    }
                }
                res.keep_alive(false);
                http::write(socket, res);
                return;
            }
            std::string previewId;
            if (resolvePrivatePreviewTarget(target, previewId)) {
                if (!findStreamConfigById(configManager.config.streams, previewId) ||
                    !streamManager.isStreamActive(previewId)) {
                    res.result(http::status::not_found);
                    res.set(http::field::content_type, "text/plain");
                    res.body() = "Preview stream not running";
                } else {
                    res.result(http::status::ok);
                    res.set(http::field::content_type, "video/MP2T");
                    res.set(http::field::cache_control, "no-store");
                }
                res.keep_alive(false);
                http::write(socket, res);
                return;
            }
            std::string httpMpegTsId;
            if (resolveHttpMpegTsTarget(configManager.config.streams, target, httpMpegTsId)) {
                if (!isStreamClientAllowed(socket, target, req)) {
                    res.result(http::status::forbidden);
                    res.set(http::field::content_type, "text/plain");
                } else {
                    res.result(http::status::ok);
                    res.set(http::field::content_type, "video/MP2T");
                    res.set(http::field::cache_control, "no-cache, no-store, must-revalidate");
                }
                res.keep_alive(false);
                http::write(socket, res);
                return;
            }

            std::string hlsId;
            std::string hlsFile;
            if (resolveHlsTarget(configManager.config.streams, target, hlsId, hlsFile)) {
                if (!isStreamClientAllowed(socket, target, req)) {
                    res.result(http::status::forbidden);
                    res.set(http::field::content_type, "text/plain");
                    res.keep_alive(false);
                    http::write(socket, res);
                    return;
                }
                const StreamConfig* hlsCfg = findStreamConfigById(configManager.config.streams, hlsId);
                const std::filesystem::path filePath = hlsCfg
                    ? hlsStorageDirectory(*hlsCfg) / hlsFile
                    : std::filesystem::path();
                int64_t archiveFrom = 0, archiveTo = 0; bool archiveEvent = false;
                const bool dynamicArchive = hlsCfg && hlsCfg->hlsArchiveEnabled &&
                    parseHlsArchivePlaylistRequest(hlsFile, archiveFrom, archiveTo, archiveEvent);
                // HEAD is a preflight, never a playback request. An idle
                // OnDemand HLS manifest does not exist until a following GET
                // activates the stream. Report that configured manifest as
                // available so HEAD-first IPTV clients proceed to GET; do not
                // start the tuner/transcoder or fabricate a segment here.
                const bool idleOnDemandManifest =
                    hlsCfg && hlsCfg->activationMode == "ondemand" &&
                    filePath.extension() == ".m3u8";
                if (!dynamicArchive && !idleOnDemandManifest &&
                    (!std::filesystem::exists(filePath) ||
                     !std::filesystem::is_regular_file(filePath))) {
                    res.result(http::status::not_found);
                    res.set(http::field::content_type, "text/plain");
                    res.keep_alive(false);
                    http::write(socket, res);
                    return;
                }
                res.result(http::status::ok);
                if (filePath.extension() == ".m3u8") res.set(http::field::content_type, "application/vnd.apple.mpegurl");
                else if (filePath.extension() == ".m4s") res.set(http::field::content_type, "video/iso.segment");
                else if (filePath.extension() == ".mp4") res.set(http::field::content_type, "video/mp4");
                else if (filePath.extension() == ".bin") res.set(http::field::content_type, "application/octet-stream");
                else res.set(http::field::content_type, "video/MP2T");
                res.set(http::field::cache_control, "no-cache, no-store, must-revalidate");
                res.set("Access-Control-Allow-Origin", "*");
                res.keep_alive(false);
                http::write(socket, res);
                return;
            }
        }

        if (req.method() == http::verb::get) {
          std::string privateHlsId, privateHlsFile;
          if (resolvePrivatePreviewHlsTarget(target, privateHlsId, privateHlsFile)) {
              // Never route this request through the subscriber/IP filter.
              // Its /api/ URL already passed the panel-auth gate.
              const auto* cfg = findStreamConfigById(
                  configManager.config.streams, privateHlsId);
              if (!cfg || !hasOutputType(*cfg, "hls")) {
                  res.result(http::status::not_found);
                  res.body() = "Private HLS preview not available";
              } else {
                  // Map by exact internal ID, not possibly colliding channel name.
                  const std::string internalTarget =
                      "/hls/" + privateHlsId + "/" + privateHlsFile;
                  std::filesystem::path directFile;
                  if (!serveHlsFile(socket, internalTarget, res, &directFile,clientIpForRequest(socket,req),declaredClientSoftware(req),false)) {
                      res.result(http::status::not_found);
                      res.body() = "Private HLS preview media not found";
                  } else if (!directFile.empty()) {
                      res.erase("Access-Control-Allow-Origin");
                      (void)sendHlsFileZeroCopy(
                          socket, directFile, res, req.version(), false);
                      return;
                  }
                  res.erase("Access-Control-Allow-Origin");
              }
              res.keep_alive(false);
              res.set(http::field::cache_control, "no-store");
              res.content_length(res.body().size());
              http::write(socket, res);
              return;
          }
          std::string previewId;
          if (resolvePrivatePreviewTarget(target, previewId)) {
            if (!findStreamConfigById(configManager.config.streams, previewId) ||
                !streamManager.isStreamActive(previewId)) {
              res.result(http::status::not_found);
              res.set(http::field::content_type, "text/plain; charset=UTF-8");
              res.body() = "Preview stream not running";
            } else {
              std::string previewToken;
              if (!privatePreviewTokenFromTarget(target, previewToken)) {
                res.result(http::status::bad_request);
                res.set(http::field::content_type, "text/plain; charset=UTF-8");
                res.body() = "Missing or invalid preview session";
              } else if (handleHttpStream(socket, target,clientIpForRequest(socket,req),declaredClientSoftware(req))) {
                return;
              } else {
                res.result(http::status::service_unavailable);
                res.body() = "Preview relay unavailable";
              }
            }
          } else {
          std::string httpMpegTsId;
          if (resolveHttpMpegTsTarget(configManager.config.streams, target, httpMpegTsId)) {
            if (!isStreamClientAllowed(socket, target, req)) {
              res.result(http::status::forbidden);
              res.set(http::field::content_type, "text/plain");
              res.body() = "Stream access denied";
            } else if (handleHttpStream(socket, target,clientIpForRequest(socket,req),declaredClientSoftware(req))) {
              return;
            }
            } else if ([&] { std::string sid, file; return resolveHlsTarget(configManager.config.streams, target, sid, file); }()) {
                if (!isStreamClientAllowed(socket, target, req)) {
                    res.result(http::status::forbidden);
                    res.set(http::field::content_type, "text/plain");
                    res.body() = "Stream access denied";
                } else {
                    std::filesystem::path directFile;
                    if(serveHlsFile(socket,target,res,&directFile,clientIpForRequest(socket,req),declaredClientSoftware(req))){
                        hlsKeepAlive=res.result()==http::status::ok &&
                            req.keep_alive() && hlsRequests<7;
                        if(!directFile.empty()){
                            if(!sendHlsFileZeroCopy(socket,directFile,res,req.version(),
                                                    hlsKeepAlive))return;
                            if(hlsKeepAlive)
                                scheduleHlsKeepAlive(std::move(socket),buffered,hlsRequests+1);
                            return;
                        }
                    }
                }
            } else if (target == "/epg.xml" || target == "/epg.xml.gz" ||
                       target == "/playlist.m3u") {
                // IPTV/OTT clients usually cannot send control-panel Basic Auth.
                // Only channels allowed for this client's IP are advertised.
                const std::string clientIp = clientIpForRequest(socket,req);
                if (clientIp.empty()) {
                    res.result(http::status::forbidden);
                    res.set(http::field::content_type, "text/plain");
                    res.body() = "Client address unavailable";
                } else {
                    const EpgAllowed allowed = [this, &clientIp](
                        const std::string& id) {
                        return isClientAllowedForStream(id, clientIp);
                    };
                    res.set("Access-Control-Allow-Origin", "*");
                    res.set(http::field::cache_control, "private, max-age=15");
                    if (target == "/playlist.m3u") {
                        const auto hostIt = req.find(http::field::host);
                        const std::string authority = hostIt == req.end()
                            ? std::string{} : std::string(hostIt->value());
                        res.set(http::field::content_type,
                                "audio/x-mpegurl; charset=UTF-8");
                        // A trusted HTTPS reverse proxy can pass this header
                        // so XMLTV/HLS links retain the browser-visible scheme.
                        const auto protoIt = req.find("X-Forwarded-Proto");
                        const bool advertisedHttps = protoIt != req.end() &&
                            toLower(std::string(protoIt->value())) == "https";
                        res.body() = buildEpgIptvPlaylist(
                            configManager.config.streams, allowed,
                            epgHttpBase(authority, configManager.config.httpPort,
                                        advertisedHttps),
                            configManager.config.httpPort);
                    } else {
                        const std::string xml = buildEpgXmltv(
                            configManager.config.streams, streamManager, allowed);
                        if (target == "/epg.xml") {
                            res.set(http::field::content_type,
                                    "application/xml; charset=UTF-8");
                            res.body() = xml;
                        } else {
                            res.set(http::field::content_type, "application/gzip");
                            if (!gzipEpgXmltv(xml, res.body())) {
                                res.result(http::status::not_implemented);
                                res.set(http::field::content_type, "text/plain");
                                res.body() = "XMLTV gzip unavailable; use /epg.xml";
                            } else {
                                res.set(http::field::content_disposition,
                                        "attachment; filename=\"epg.xml.gz\"");
                            }
                        }
                    }
                }
            } else if (target == "/" || target == "/index.html") {
                res.body() = renderIndexPage();
            } else if (target == "/oscam-mini") {
                res.set(http::field::content_type, "text/html; charset=UTF-8");
                res.body() = OscamMiniManager::instance().renderPage();
            } else if (target == "/api/oscam-mini/status") {
                res.set(http::field::content_type, "application/json");
                res.body() = OscamMiniManager::instance().statusJson();
            } else if (target == "/api/oscam-mini/settings") {
                res.set(http::field::content_type, "application/json");
                res.body() = OscamMiniManager::instance().settingsJson();
            } else if (target == "/preview/mpegts.min.js" ||
                       target == "/preview/hls.min.js" ||
                       target == "/licenses/mpegts.js.txt" ||
                       target == "/licenses/hls.js.txt") {
                const std::string_view asset = dvbstreamer5::web::embeddedWebAsset(target);
                if (asset.empty()) {
                    res.result(http::status::not_found);
                    res.set(http::field::content_type, "text/plain; charset=UTF-8");
                    res.body() = "Embedded web asset is unavailable.";
                } else {
                    const bool isJavaScript = target.rfind("/preview/", 0) == 0;
                    res.set(http::field::content_type, isJavaScript
                        ? "application/javascript; charset=UTF-8"
                        : "text/plain; charset=UTF-8");
                    res.set(http::field::cache_control, "private, max-age=3600");
                    res.body().assign(asset.data(), asset.size());
                }
            } else if (target.rfind("/api/streams/", 0) == 0 &&
                       target.size() > std::string("/api/streams//preview").size() &&
                       target.compare(target.size() - std::string("/preview").size(),
                                      std::string("/preview").size(), "/preview") == 0) {
                res.set(http::field::content_type, "application/json; charset=UTF-8");
                res.set(http::field::cache_control, "no-store");
                const std::string encodedId = target.substr(std::string("/api/streams/").size(),
                    target.size() - std::string("/api/streams/").size() - std::string("/preview").size());
                const std::string streamId = urlDecode(encodedId);
                const StreamConfig* cfg = findStreamConfigById(configManager.config.streams, streamId);
                if (!cfg || streamId.empty() || streamId.find('/') != std::string::npos) {
                    res.result(http::status::not_found);
                    res.body() = R"({"error":"stream_not_found"})";
                } else {
                    Json::Value manifest(Json::objectValue);
                    manifest["stream_id"] = cfg->id;
                    manifest["name"] = cfg->name;
                    const bool active = streamManager.isStreamActive(cfg->id);
                    manifest["active"] = active;
                    manifest["input_mode"] = cfg->inputMode;
                    manifest["input_is_hls"] = toLower(cfg->inputMode) == "hls" ||
                        toLower(cfg->inputUri).find(".m3u8") != std::string::npos;
                    Json::Value sources(Json::arrayValue);
                    // V507: Preview is not a public stream client. Always use
                    // the panel-authenticated paths so admin viewing is not
                    // restricted by subscriber IP or external stream middleware.
                    const std::string cleanId = cleanPathToken(cfg->id);
                    const bool safeId = !cleanId.empty() && cleanId == cfg->id;
                    if (safeId && active) {
                        Json::Value source(Json::objectValue);
                        source["id"] = "private-http";
                        source["label"] = "Административный HTTP MPEG-TS";
                        source["kind"] = "http";
                        source["preview_kind"] = "mpegts";
                        source["preview_url"] =
                            "/api/streams/" + cleanId + "/preview.ts";
                        sources.append(std::move(source));
                        // If this channel also publishes HLS, offer the already
                        // running playlist as an alternate browser transport.
                        // No upstream URL, access token or satellite URI leaks.
                        if (hasOutputType(*cfg, "hls")) {
                            Json::Value hls(Json::objectValue);
                            hls["id"] = "private-hls";
                            hls["label"] = "Административный HLS";
                            hls["kind"] = "hls";
                            hls["preview_kind"] = "hls";
                            hls["preview_url"] =
                                "/api/streams/" + cleanId + "/preview.hls/video.m3u8";
                            sources.append(std::move(hls));
                        }
                    }
                    manifest["sources"] = std::move(sources);
                    Json::StreamWriterBuilder writer;
                    res.body() = Json::writeString(writer, manifest);
                }
            } else if (target == "/api/graphics") {
                res.set(http::field::content_type,"application/json");
                res.set(http::field::cache_control,"no-store");
                Json::Value out(Json::objectValue);
                if(apiKeyAttempt||!(isAuthorized(req)||isPanelSessionAuthorized(req))){
                    res.result(http::status::forbidden);out["error"]="Admin required";
                }else{
                    out["entries"]=configManager.broadcastGraphicsSnapshot();
                    Json::Value channels(Json::arrayValue);
                    for(const auto& s:configManager.config.streams){
                        if(!s.transcodeEnabled||s.transcodeVideoCodec=="copy"||s.transcodeVideoDecoder=="nvidia_hw")continue;
                        Json::Value item(Json::objectValue);item["id"]=s.id;item["name"]=s.name;channels.append(item);
                    }
                    out["streams"]=channels;
                }
                Json::StreamWriterBuilder writer;writer["indentation"]="";
                res.body()=Json::writeString(writer,out);
            } else if (target == "/api/tickers") {
                res.set(http::field::content_type, "application/json");
                Json::Value response(Json::objectValue);
                response["entries"] = configManager.tickerOverlaysSnapshot();
                response["storage"] = "ticker-overlays.json";
                response["fonts"] = dvbstreamer5::media::ticker::TickerOverlay::fontList();
                response["available"] = dvbstreamer5::media::ticker::TickerOverlay::available();
                Json::Value streams(Json::arrayValue);
                for (const auto& cfg : configManager.config.streams) {
                    Json::Value item(Json::objectValue);
                    item["id"] = cfg.id;
                    item["name"] = cfg.name;
                    item["transcode_enabled"] = cfg.transcodeEnabled;
                    item["video_codec"] = cfg.transcodeVideoCodec;
                    item["video_decoder"] = cfg.transcodeVideoDecoder;
                    streams.append(item);
                }
                response["streams"] = streams;
                Json::StreamWriterBuilder writer;
                res.body() = Json::writeString(writer, response);
            } else if (target=="/api/cluster/route" ||
                       target.rfind("/api/cluster/route?",0)==0) {
                res.set(http::field::content_type,"application/json");
                res.set(http::field::cache_control,"no-store");
                Json::Value payload(Json::objectValue);
                // Only a panel session or an allowlisted least-privilege
                // middleware key may request route metadata.
                if(!(apiKeyGranted || isAuthorized(req) ||
                     isPanelSessionAuthorized(req))){
                    res.result(http::status::forbidden);
                    payload["error"]="Cluster route API unauthorized";
                }else if(target.size()>1024U){
                    res.result(http::status::bad_request);
                    payload["error"]="Cluster route query too long";
                }else{
                    const auto id=urlDecode(queryValue(target,"stream_id"));
                    const auto format=queryValue(target,"format");
                    const auto ip=urlDecode(queryValue(target,"client_ip"));
                    if(!dvbstreamer5::cluster::routing::safeChannelId(id) ||
                       (format!="ts" && format!="hls") ||
                       ip.empty() || normalizeIpAddress(ip).empty()){
                        res.result(http::status::bad_request);
                        payload["error"]="Expected stream_id, format=ts|hls and client_ip";
                    }else if(!isClientAllowedForStream(id,ip) &&
                             !dvbstreamer5::stream_auth::enabled(configManager.config,id)){
                        res.result(http::status::forbidden);
                        payload["error"]="Subscriber IP not authorized";
                    }else{
                        // This endpoint is discovery, never a playback
                        // authorization grant; the actual origin rechecks
                        // subscriber policy and external middleware.
                        payload=clusterChooseStream(id,format=="hls",ip);
                        if(payload.get("result","").asString()!="ok")
                            res.result(http::status::service_unavailable);
                    }
                }
                Json::StreamWriterBuilder writer;writer["indentation"]="";
                res.body()=Json::writeString(writer,payload);
            } else if (target == "/api/cluster/config" ||
                       target == "/api/cluster/status") {
                res.set(http::field::content_type,"application/json");
                // Enforce full panel admin even if an API key scope changes.
                if(apiKeyAttempt ||
                   !(isAuthorized(req)||isPanelSessionAuthorized(req))){
                    res.result(http::status::forbidden);
                    res.body()=R"({"error":"Cluster administration requires panel login"})";
                }else{
                    res.body()=target=="/api/cluster/config" ?
                        clusterPeerConfiguration():clusterPeerStatus();
                }
            } else if (target == "/api/tls/status") {
                res.set(http::field::content_type,"application/json");
                res.set(http::field::cache_control,"no-store");
                if(apiKeyAttempt ||
                   !(isAuthorized(req)||isPanelSessionAuthorized(req))){
                    res.result(http::status::forbidden);
                    res.body()=R"({"error":"TLS administration requires panel login"})";
                }else{
                    Json::StreamWriterBuilder writer;writer["indentation"]="";
                    res.body()=Json::writeString(writer,
                        dvbstreamer5::tls::status(configManager.config.httpPort));
                }
            } else if (target == "/api/security/proxy") {
                res.set(http::field::content_type,"application/json");
                Json::Value response(Json::objectValue);
                response["trust_local_proxy_real_ip"]=trustLocalProxyIp_.load(std::memory_order_relaxed);
                Json::StreamWriterBuilder writer;writer["indentation"]="";
                res.body()=Json::writeString(writer,response);
            } else if (target == "/api/interfaces") {
                res.set(http::field::content_type, "application/json");
                res.body() = listInterfaces();
            } else if (target == "/api/system-metrics") {
              res.set(http::field::content_type, "application/json");
              httpMetricsRequestCount.fetch_add(1, std::memory_order_relaxed);
              res.body() = systemMetrics();
            } else if (target.rfind("/api/system-load-history", 0) == 0 &&
                       (target.size() == 24U || target[24] == '?')) {
              // Protected by the existing /api/* control-panel authentication.
              // Never trust an unbounded client-supplied range.
              res.set(http::field::content_type, "application/json");
              uint64_t period = 3600;
              const std::string requested = queryValue(target, "period");
              if (requested == "360" || requested == "3600" || requested == "86400") {
                  period = static_cast<uint64_t>(std::stoull(requested));
              }
              res.body() = systemLoadHistory(period);
            } else if (target == "/api/mpts/status") {
                res.set(http::field::content_type, "application/json");
                Json::StreamWriterBuilder writer;
                res.body() = Json::writeString(writer, streamManager.mptsSnapshot());
            } else if (target == "/api/backup-files") {
                res.set(http::field::content_type, "application/json");
                res.body() = listBackupFiles();
            } else if (target.rfind("/api/epg-udp/preview?output_id=", 0) == 0) {
                res.set(http::field::content_type, "application/json");
                res.set(http::field::cache_control, "no-store");
                std::string outputId = target.substr(
                    std::string("/api/epg-udp/preview?output_id=").size());
                const auto amp = outputId.find('&');
                if (amp != std::string::npos) outputId.resize(amp);
                outputId = urlDecode(outputId);
                // Invalid/nonexistent output IDs must not enumerate anything.
                const bool validId = !outputId.empty() && outputId.size() <= 64U &&
                    std::all_of(outputId.begin(), outputId.end(), [](unsigned char c) {
                        return std::isalnum(c) || c == '-' || c == '_';
                    });
                const bool found = validId && std::any_of(
                    configManager.config.epgUdpOutputs.begin(),
                    configManager.config.epgUdpOutputs.end(),
                    [&](const EpgUdpOutputConfig& cfg) { return cfg.id == outputId; });
                if (!found) {
                    res.result(http::status::not_found);
                    res.body() = R"({"error":"WISI EPG output not found"})";
                } else {
                    Json::StreamWriterBuilder writer;
                    writer["indentation"] = "";
                    res.body() = Json::writeString(writer,
                        streamManager.epgUdpPreview(outputId));
                }
            } else if (target.rfind("/api/tile-clipboard/export?kind=", 0) == 0) {
                res.set(http::field::content_type, "application/json");
                res.set(http::field::cache_control, "no-store");
                // Only an authenticated panel administrator may copy tiles.
                if (apiKeyAttempt ||
                    !(isAuthorized(req) || isPanelSessionAuthorized(req))) {
                    res.result(http::status::forbidden);
                    res.body() = R"({"result":"error","error":"Admin session required"})";
                } else {
                    const std::string query = target.substr(
                        std::string("/api/tile-clipboard/export?kind=").size());
                    const auto idPos = query.find("&id=");
                    if (idPos == std::string::npos) {
                        res.result(http::status::bad_request);
                        res.body() = R"({"result":"error","error":"Invalid tile request"})";
                    } else {
                        const auto kind = query.substr(0, idPos);
                        const auto id = urlDecode(query.substr(idPos + 4U));
                        res.body() = handleTileClipboardExport(kind, id);
                    }
                }
            } else if (target == "/api/epg-udp/status") {
                res.set(http::field::content_type, "application/json");
                // Autostart-only updates must not restart active UDP senders.
                // Status therefore reads current config, not a worker snapshot.
                Json::Value status(Json::objectValue), outputs(Json::arrayValue);
                for (const auto& output : configManager.config.epgUdpOutputs)
                    outputs.append(output.toJson());
                status["outputs"] = std::move(outputs);
                Json::StreamWriterBuilder writer;
                res.body() = Json::writeString(writer, status);
            } else if (target == "/api/xmltv/status") {
                res.set(http::field::content_type, "application/json");
                Json::StreamWriterBuilder writer;
                res.body() = Json::writeString(writer,
                    streamManager.externalXmltvStatus());
            } else if (target == "/api/xmltv/channels" ||
                       target.rfind("/api/xmltv/channels?source_id=", 0) == 0) {
                res.set(http::field::content_type, "application/json");
                std::string sourceId;
                constexpr char sourceQuery[] = "/api/xmltv/channels?source_id=";
                if (target.size() > sizeof(sourceQuery) - 1U) {
                    sourceId = target.substr(sizeof(sourceQuery) - 1U);
                    const auto amp = sourceId.find('&');
                    if (amp != std::string::npos) sourceId.resize(amp);
                    sourceId = urlDecode(sourceId);
                }
                if (sourceId.size() > 128U) {
                    res.result(http::status::bad_request);
                    res.body() = R"({"error":"Invalid XMLTV source ID"})";
                } else {
                    Json::StreamWriterBuilder writer;
                    res.body() = Json::writeString(writer,
                        streamManager.externalXmltvChannels(sourceId));
                }
            } else if (target.rfind("/api/media-tracks?stream_id=", 0) == 0) {
                res.set(http::field::content_type, "application/json");
                res.set(http::field::cache_control, "no-store");
                std::string id=target.substr(
                    std::string("/api/media-tracks?stream_id=").size());
                const auto amp=id.find('&');
                if(amp!=std::string::npos)id.resize(amp);
                id=urlDecode(id);
                if(id.empty()||id.size()>256 ||
                   !findStreamConfigById(configManager.config.streams,id)) {
                    res.result(http::status::bad_request);
                    res.body()=R"({"error":"Unknown or invalid stream ID"})";
                } else {
                    Json::StreamWriterBuilder writer;
                    res.body()=Json::writeString(writer,streamManager.mediaTracks(id));
                }
            } else if (target.rfind("/api/dvb-subtitles?stream_id=", 0) == 0) {
                res.set(http::field::content_type, "application/json");
                std::string streamId = target.substr(
                    std::string("/api/dvb-subtitles?stream_id=").size());
                const auto amp = streamId.find('&');
                if (amp != std::string::npos) streamId.resize(amp);
                if (streamId.empty() || streamId.size() > 256U) {
                    res.result(http::status::bad_request);
                    res.body() = R"({"error":"Invalid stream id"})";
                } else {
                    Json::StreamWriterBuilder writer;
                    res.body() = Json::writeString(
                        writer, streamManager.dvbSubtitleTracks(streamId));
                }
            } else if (target.rfind("/api/epg?stream_id=", 0) == 0) {
                res.set(http::field::content_type, "application/json");
                std::string streamId = target.substr(
                    std::string("/api/epg?stream_id=").size());
                const auto amp = streamId.find('&');
                if (amp != std::string::npos) streamId.resize(amp);
                if (streamId.empty() || streamId.size() > 256) {
                    res.result(http::status::bad_request);
                    res.body() = R"({"error":"Invalid stream id"})";
                } else {
                    Json::StreamWriterBuilder writer;
                    res.body() = Json::writeString(
                        writer, streamManager.epgSnapshot(streamId));
                }
            } else if (target == "/api/instance/identity") {
                res.set(http::field::content_type, "application/json");
                res.set(http::field::cache_control, "no-store");
                if (apiKeyAttempt ||
                    !(isPanelSessionAuthorized(req) || isAuthorized(req))) {
                    res.result(http::status::forbidden);
                    res.body() = R"({"result":"error","error":"Panel login required"})";
                } else {
                    const char* rawInstance = std::getenv("DVBSTREAMER5_INSTANCE_ID");
                    Json::Value identity(Json::objectValue);
                    identity["result"] = "ok";
                    identity["instance"] = rawInstance && *rawInstance ? rawInstance : "legacy";
                    identity["port"] = configManager.config.httpPort;
                    Json::StreamWriterBuilder writer;
                    writer["indentation"] = "";
                    res.body() = Json::writeString(writer, identity);
                }
            } else if (target == "/api/update/status") {
                res.set(http::field::content_type, "application/json");
                // Only fixed phase words can enter the JSON response.
                std::ifstream statusFile(dvbInstanceRoot() + "/update-status");
                std::string phase;
                if (!std::getline(statusFile, phase) ||
                    (phase != "downloading" && phase != "verifying" &&
                     phase != "installing" && phase != "restarting" &&
                     phase != "done" && phase != "error")) phase = "idle";
                res.set(http::field::cache_control, "no-store");
                res.body() = std::string(R"({"phase":")") + phase + R"("})";
            } else if (target == "/api/update/check") {
                // Fixed download host; never accept a URL from the browser.
                res.set(http::field::content_type, "application/json");
                res.set(http::field::cache_control, "no-store");
                const std::string updaterPath = dvbInstanceRoot() + "/updater.sh";
                std::ifstream updaterFile(updaterPath);
                if (!updaterFile.good()) {
                    res.result(http::status::service_unavailable);
                    res.body() = R"({"result":"error","error":"Updater missing in this instance: install portable bundle updater.sh"})";
                } else {
                    const std::string command = std::string("/bin/bash ") +
                        updaterPath + " check " + std::string(kProgramVersion) +
                        " 2>&1";
                    std::string output;
                    int exitCode = -1;
                    if (FILE* pipe = popen(command.c_str(), "r")) {
                        char buffer[1024];
                        while (output.size() < 4096 && fgets(buffer, sizeof(buffer), pipe))
                            output += buffer;
                        exitCode = pclose(pipe);
                    }
                    Json::Value parsed;
                    Json::CharReaderBuilder reader;
                    std::string parseErrors;
                    std::istringstream jsonInput(output);
                    if (!output.empty() && output.size() < 4096 &&
                        Json::parseFromStream(reader, jsonInput, &parsed, &parseErrors) &&
                        parsed.isObject() && parsed.isMember("result")) {
                        if (parsed["result"].asString() != "ok" || exitCode != 0)
                            res.result(http::status::service_unavailable);
                        res.body() = output;
                    } else {
                        // Return the actual updater error, JSON-escaped by JsonCpp.
                        // Previously 2>/dev/null hid all Bash, curl and permission
                        // diagnostics, leaving only an unhelpful generic message.
                        res.result(http::status::service_unavailable);
                        Json::Value failure;
                        failure["result"] = "error";
                        std::string detail = output;
                        const auto lastLine = detail.find_last_of("\\r\\n");
                        if (lastLine != std::string::npos && lastLine + 1 < detail.size())
                            detail = detail.substr(lastLine + 1);
                        if (detail.size() > 300)
                            detail = detail.substr(detail.size() - 300);
                        if (detail.empty())
                            detail = "Bash updater exited without output (check service user and server logs)";
                        failure["error"] = "Updater check failed: " + detail;
                        failure["exit_status"] = exitCode;
                        Json::StreamWriterBuilder writer;
                        res.body() = Json::writeString(writer, failure);
                    }
                }
            } else if (target == "/api/state") {
                res.set(http::field::content_type, "application/json");
                // 202.68: server-side A/B probe for the /api/state allocation path.
                // With DVBSTREAMER5_STATE_API_DIAG_BYPASS=1 the remote browser may remain
                // open and keep polling, but currentState() and its large JSON tree
                // are not built. Streaming/media paths are untouched.
                const char* stateBypassEnv = std::getenv("DVBSTREAMER5_STATE_API_DIAG_BYPASS");
                const bool stateBypass =
                    stateBypassEnv && *stateBypassEnv && std::strcmp(stateBypassEnv, "0") != 0;
                std::string stateBody;
                if (stateBypass) {
                    stateBody = std::string(R"({"diagnostic_state_bypass":true,"program_version":")") + kProgramVersion + R"("})";
                } else {
                    stateBody = currentState();
                }
                httpStateRequestCount.fetch_add(1, std::memory_order_relaxed);
                httpStateResponseBytes.fetch_add(
                    static_cast<uint64_t>(stateBody.size()), std::memory_order_relaxed);
                httpStateLastResponseBytes.store(
                    static_cast<uint64_t>(stateBody.size()), std::memory_order_relaxed);
                {
                    std::lock_guard<std::mutex> diagLock(httpDiagMutex);
                    httpStateWorkerThreads.insert(std::this_thread::get_id());
                }
                res.body() = std::move(stateBody);
            } else if (target == "/api/dvb-adapters") {
                res.set(http::field::content_type, "application/json");
                res.body() = dvbAdapters();
            } else if (target == "/api/hardware-ci") {
                res.set(http::field::content_type,"application/json");
                res.set(http::field::cache_control,"no-store");
                if(apiKeyAttempt||!(isAuthorized(req)||isPanelSessionAuthorized(req))){
                    res.result(http::status::forbidden);res.body()=R"({"error":"Admin required"})";
                }else{
                    Json::StreamWriterBuilder writer;
                    res.body()=Json::writeString(writer,dvbstreamer5::media::hardware_ci::inventory());
                }
            } else if (target == "/api/ca-manager") {
                res.set(http::field::content_type, "application/json");
                res.body() = caManagerStatus();
            } else if (target.rfind("/api/quality-history", 0) == 0) {
                res.set(http::field::content_type, "application/json");
                res.body() = qualityHistory(target);
            } else if (target == "/health") {
                // Opaque per-process generation; keep the existing health body
                // for external probes. The panel must see a different process,
                // not merely a brief network failure or a reload of the old one.
                static const auto generation = std::to_string(
                    std::chrono::steady_clock::now().time_since_epoch().count());
                res.set(http::field::content_type, "text/plain");
                res.set(http::field::cache_control, "no-store");
                res.set("X-DVBStreamer5-Generation", generation);
                res.body() = "Healthy";
            } else {
                res.result(http::status::not_found);
                res.body() = "Not Found";
            }
          } // end normal GET routing; private preview is handled above
        } else if (req.method() == http::verb::post) {
            std::string closingPreviewId;
            if (resolvePrivatePreviewCloseTarget(target, closingPreviewId)) {
                res.set(http::field::content_type, "application/json");
                Json::Value payload;
                Json::CharReaderBuilder builder;
                std::string error;
                std::istringstream input(req.body());
                if (req.body().size() > 256 ||
                    !Json::parseFromStream(builder, input, &payload, &error) ||
                    !payload.isObject() || !payload["session"].isString() ||
                    !validPreviewSessionToken(payload["session"].asString()) ||
                    !findStreamConfigById(configManager.config.streams, closingPreviewId)) {
                    res.result(http::status::bad_request);
                    res.body() = R"({"error":"Invalid preview close request"})";
                } else {
                    const bool closed = streamManager.closePreviewSession(
                        closingPreviewId, payload["session"].asString());
                    res.body() = closed ? R"({"closed":true})" : R"({"closed":false})";
                }
            } else if(target=="/api/tls/selfsigned" ||
                       target=="/api/tls/letsencrypt") {
                res.set(http::field::content_type,"application/json");
                res.set(http::field::cache_control,"no-store");
                const auto requested=req.find("X-Requested-With");
                Json::Value answer(Json::objectValue);
                if(apiKeyAttempt ||
                   !(isAuthorized(req)||isPanelSessionAuthorized(req)) ||
                   requested==req.end() || requested->value()!="DVBStreamer5"){
                    res.result(http::status::forbidden);
                    answer["error"]="Administrator authentication required";
                }else{
                    Json::Value input;
                    Json::CharReaderBuilder parser;
                    std::string parseError;
                    std::istringstream in(req.body());
                    if(req.body().size()>1024 ||
                       !Json::parseFromStream(parser,in,&input,&parseError) ||
                       !input.isObject()){
                        res.result(http::status::bad_request);
                        answer["error"]="Invalid certificate request";
                    }else{
                        const bool le=(target=="/api/tls/letsencrypt");
                        const bool validTypes=(!le || input["enabled"].isBool()) &&
                            (!input.isMember("domain") || input["domain"].isString()) &&
                            (!input.isMember("email") || input["email"].isString()) &&
                            (!input.isMember("https_port") ||
                             input["https_port"].isInt() || input["https_port"].isUInt());
                        if(!validTypes){
                            res.result(http::status::bad_request);
                            answer["error"]="Invalid TLS field types";
                        }else{
                            const bool enabled=le && input["enabled"].asBool();
                            const auto domain=input.get("domain","").asString();
                            const auto email=input.get("email","").asString();
                            const int httpsPort=input.get("https_port",9443).asInt();
                            answer=le?dvbstreamer5::tls::LetsEncryptModule::setEnabled(
                                enabled,domain,email,configManager.config.httpPort,httpsPort):
                                dvbstreamer5::tls::SelfSignedModule::generate(
                                    domain,configManager.config.httpPort,httpsPort);
                            if(answer.get("result","").asString()=="error")
                                res.result(http::status::bad_request);
                        }
                    }
                }
                Json::StreamWriterBuilder writer;writer["indentation"]="";
                res.body()=Json::writeString(writer,answer);
            } else if (target == "/api/security/proxy") {
                res.set(http::field::content_type,"application/json");
                const auto requestedWith=req.find("X-Requested-With");
                Json::Value payload,reply(Json::objectValue);
                Json::CharReaderBuilder reader;std::string error;
                std::istringstream source(req.body());
                if(requestedWith==req.end() ||
                   requestedWith->value()!="DVBStreamer5" ||
                   req.body().size()>512 ||
                   !Json::parseFromStream(reader,source,&payload,&error) ||
                   !payload.isObject() ||
                   !payload["trust_local_proxy_real_ip"].isBool()){
                    res.result(http::status::bad_request);
                    reply["error"]="Invalid proxy security settings";
                }else{
                    const bool previous=configManager.config.trustLocalProxyRealIp;
                    configManager.config.trustLocalProxyRealIp=
                        payload["trust_local_proxy_real_ip"].asBool();
                    if(!configManager.save()){
                        configManager.config.trustLocalProxyRealIp=previous;
                        res.result(http::status::internal_server_error);
                        reply["error"]="Cannot save proxy security settings";
                    }else{
                        trustLocalProxyIp_.store(
                            configManager.config.trustLocalProxyRealIp,std::memory_order_relaxed);
                        reply["result"]="ok";
                        reply["trust_local_proxy_real_ip"]=
                            configManager.config.trustLocalProxyRealIp;
                    }
                }
                Json::StreamWriterBuilder writer;writer["indentation"]="";
                res.body()=Json::writeString(writer,reply);
            } else if (target == "/api/network/udp-input-filter") {
                res.set(http::field::content_type, "application/json");
                Json::Value payload;
                Json::CharReaderBuilder builder;
                std::string parseError;
                std::istringstream input(req.body());
                Json::Value reply(Json::objectValue);
                if (req.body().size() > 4096 ||
                    !Json::parseFromStream(builder, input, &payload, &parseError) ||
                    !payload.isObject() || !payload["address"].isString() ||
                    !payload["enabled"].isBool()) {
                    res.result(http::status::bad_request);
                    reply["result"] = "error";
                    reply["error"] = "Invalid UDP input filter request";
                } else {
                    const std::string address = payload["address"].asString();
                    const bool enabled = payload["enabled"].asBool();
                    const auto interfaces = enumerateNetworkInterfaces();
                    const auto iface = std::find_if(interfaces.begin(), interfaces.end(),
                        [&address](const NetworkInterface& candidate) {
                            return candidate.address == address && candidate.name != "lo" &&
                                   candidate.address.rfind("127.", 0) != 0;
                        });
                    if (iface == interfaces.end()) {
                        res.result(http::status::bad_request);
                        reply["result"] = "error";
                        reply["error"] = "Network interface is unavailable";
                    } else {
                        const auto previous = configManager.config.udpInputFilterInterfaces;
                        auto next = previous;
                        next.erase(std::remove(next.begin(), next.end(), address), next.end());
                        if (enabled) next.push_back(address);
                        std::sort(next.begin(), next.end());
                        next.erase(std::unique(next.begin(), next.end()), next.end());
                        configManager.config.udpInputFilterInterfaces = next;

                        std::string firewallError;
                        if (!dvbstreamer5::network::UdpInputFirewall::apply(
                                configManager.config, firewallError)) {
                            configManager.config.udpInputFilterInterfaces = previous;
                            std::string rollbackError;
                            (void)dvbstreamer5::network::UdpInputFirewall::apply(
                                configManager.config, rollbackError);
                            res.result(http::status::bad_request);
                            reply["result"] = "error";
                            reply["error"] = firewallError;
                        } else if (!configManager.save()) {
                            configManager.config.udpInputFilterInterfaces = previous;
                            std::string rollbackError;
                            (void)dvbstreamer5::network::UdpInputFirewall::apply(
                                configManager.config, rollbackError);
                            res.result(http::status::internal_server_error);
                            reply["result"] = "error";
                            reply["error"] = "Unable to save configuration";
                        } else {
                            reply["result"] = "ok";
                            reply["address"] = address;
                            reply["enabled"] = enabled;
                        }
                    }
                }
                Json::StreamWriterBuilder writer;
                writer["indentation"] = "";
                res.body() = Json::writeString(writer, reply);
            } else if (target == "/api/oscam-mini/save") {
                res.set(http::field::content_type, "application/json");
                const std::string oscamSaveResult = OscamMiniManager::instance().saveSettingsJson(req.body());
                res.body() = oscamSaveResult;

                Json::Value oscamSaveJson;
                Json::CharReaderBuilder oscamSaveReader;
                std::string oscamSaveErrors;
                std::istringstream oscamSaveInput(oscamSaveResult);
                if (Json::parseFromStream(oscamSaveReader, oscamSaveInput, &oscamSaveJson, &oscamSaveErrors) &&
                    oscamSaveJson.get("ok", false).asBool()) {
                    CardManager::instance().configure(configManager.config.camClients);
                }
            } else if (target == "/api/oscam-mini/action") {
                res.set(http::field::content_type, "application/json");
                res.body() = OscamMiniManager::instance().serviceActionJson(req.body());
            } else if (target == "/api/oscam-mini/reader-action") {
                res.set(http::field::content_type, "application/json");
                res.set(http::field::cache_control, "no-store");
                if (apiKeyAttempt ||
                    !(isAuthorized(req) || isPanelSessionAuthorized(req))) {
                    res.result(http::status::forbidden);
                    res.body() = R"({"ok":false,"error":"Admin session required"})";
                } else {
                    res.body() = OscamMiniManager::instance().readerActionJson(req.body());
                }
            } else if (target == "/api/epg-udp/action") {
                // Runtime Start/Stop and persistent autostart are independent.
                // Update one output by ID while preserving all channel mappings.
                res.set(http::field::content_type, "application/json");
                Json::Value result(Json::objectValue), payload;
                Json::CharReaderBuilder parser;
                std::string parseError;
                std::istringstream input(req.body());
                if (req.body().size() > 4096U ||
                    !Json::parseFromStream(parser, input, &payload, &parseError) ||
                    !payload.isObject() || !payload["id"].isString() ||
                    !payload["action"].isString()) {
                    res.result(http::status::bad_request);
                    result["result"] = "error";
                    result["error"] = "Invalid WISI EPG action";
                } else {
                    const std::string id = payload["id"].asString();
                    const std::string action = payload["action"].asString();
                    auto& outputs = configManager.config.epgUdpOutputs;
                    auto it = std::find_if(outputs.begin(), outputs.end(),
                        [&](const EpgUdpOutputConfig& o) { return o.id == id; });
                    if (it == outputs.end()) {
                        res.result(http::status::not_found);
                        result["result"] = "error";
                        result["error"] = "WISI EPG output not found";
                    } else if (action != "start" && action != "stop" &&
                               (action != "autostart" || !payload["auto_start"].isBool())) {
                        res.result(http::status::bad_request);
                        result["result"] = "error";
                        result["error"] = "Expected start, stop or autostart with boolean auto_start";
                    } else {
                        const bool previousEnabled = it->enabled;
                        const bool previousAutoStart = it->autoStart;
                        if (action == "start") it->enabled = true;
                        else if (action == "stop") it->enabled = false;
                        else it->autoStart = payload["auto_start"].asBool();
                        if (!configManager.save()) {
                            it->enabled = previousEnabled;
                            it->autoStart = previousAutoStart;
                            res.result(http::status::internal_server_error);
                            result["result"] = "error";
                            result["error"] = "Cannot save WISI EPG state";
                        } else {
                            if (action != "autostart")
                                streamManager.configureEpgUdpOutputs();
                            Json::Value current(Json::arrayValue);
                            for (const auto& output : outputs)
                                current.append(output.toJson());
                            result["result"] = "ok";
                            result["status"]["outputs"] = std::move(current);
                        }
                    }
                }
                Json::StreamWriterBuilder writer;
                writer["indentation"] = "";
                res.body() = Json::writeString(writer, result);
            } else if (target == "/api/epg-udp/save") {
                res.set(http::field::content_type, "application/json");
                Json::Value result(Json::objectValue), payload;
                Json::CharReaderBuilder parser;
                std::string parseError;
                std::istringstream input(req.body());
                if (req.body().size() > 128U * 1024U ||
                    !Json::parseFromStream(parser, input, &payload, &parseError) ||
                    !payload["outputs"].isArray() || payload["outputs"].size() > 8U) {
                    res.result(http::status::bad_request);
                    result["result"] = "error";
                    result["error"] = "Expected EPG UDP outputs array (maximum 8)";
                } else {
                    std::vector<EpgUdpOutputConfig> outputs;
                    std::set<std::string> ids;
                    std::string error;
                    std::set<std::string> streams;
                    for (const auto& ch : configManager.config.streams)
                        streams.insert(ch.id);
                    for (const auto& entry : payload["outputs"]) {
                        if (!entry.isObject()) { error = "Output must be an object"; break; }
                        auto cfg = EpgUdpOutputConfig::fromJson(entry);
                        if (cfg.id.empty() || cfg.id.size() > 64U ||
                            !std::all_of(cfg.id.begin(), cfg.id.end(), [](unsigned char c) {
                                return std::isalnum(c) || c == '-' || c == '_';
                            }) || !ids.insert(cfg.id).second) {
                            error = "Invalid or duplicate output ID"; break;
                        }
                        if (!EpgUdpOutputManager::validDestination(cfg.outputHost) ||
                            cfg.outputPort < 1 || cfg.outputPort > 65535 ||
                            (!cfg.interfaceAddress.empty() &&
                             !EpgUdpOutputManager::validInterface(cfg.interfaceAddress))) {
                            error = "Expected IPv4 unicast/multicast and valid interface IP"; break;
                        }
                        // A newly created WISI EPG tile may have zero
                        // services. Channel assignment happens later from
                        // the tile editor. The EIT sender stays idle then.
                        std::set<std::string> uniqueServices;
                        for (const auto& svc : cfg.services) {
                            const bool external = svc.streamId.empty();
                            const std::string key = external
                                ? "xmltv:" + svc.xmltvSourceId + ":" + svc.xmltvChannelId
                                : "stream:" + svc.streamId;
                            const bool validExternal = !svc.xmltvSourceId.empty() &&
                                !svc.xmltvChannelId.empty() &&
                                std::any_of(configManager.config.xmltvSources.begin(),
                                    configManager.config.xmltvSources.end(),
                                    [&](const XmltvSourceConfig& src) {
                                        return src.id == svc.xmltvSourceId && src.enabled;
                                    });
                            if ((external ? !validExternal : !streams.count(svc.streamId)) ||
                                !uniqueServices.insert(key).second) {
                                error = "Invalid or duplicate tile/XMLTV channel in EPG UDP output";
                                break;
                            }
                        }
                        if (!error.empty()) break;
                        outputs.push_back(std::move(cfg));
                    }
                    if (error.empty()) {
                        const auto previous = configManager.config.epgUdpOutputs;
                        configManager.config.epgUdpOutputs = std::move(outputs);
                        if (!configManager.save()) {
                            configManager.config.epgUdpOutputs = previous;
                            error = "Cannot persist EPG UDP settings";
                        } else {
                            streamManager.configureExternalXmltvSources();
                            streamManager.configureEpgUdpOutputs();
                            result["result"] = "ok";
                            result["status"] = streamManager.epgUdpStatus();
                        }
                    }
                    if (!error.empty()) {
                        res.result(http::status::bad_request);
                        result["result"] = "error";
                        result["error"] = error;
                    }
                }
                Json::StreamWriterBuilder writer;
                res.body() = Json::writeString(writer, result);
            } else if (target == "/api/xmltv/save" ||
                       target == "/api/xmltv/refresh") {
                res.set(http::field::content_type, "application/json");
                Json::Value result(Json::objectValue);
                Json::CharReaderBuilder parser;
                Json::Value payload;
                std::string parseError;
                std::istringstream input(req.body());
                if (req.body().size() > 128U * 1024U ||
                    !Json::parseFromStream(parser, input, &payload, &parseError)) {
                    res.result(http::status::bad_request);
                    result["result"] = "error";
                    result["error"] = "Invalid XMLTV request (128 KiB maximum)";
                } else if (target == "/api/xmltv/refresh") {
                    const std::string id = payload.get("id", "").asString();
                    if (!streamManager.refreshExternalXmltv(id)) {
                        res.result(http::status::not_found);
                        result["result"] = "error";
                        result["error"] = "Unknown XMLTV source";
                    } else {
                        result["result"] = "ok";
                        result["status"] = streamManager.externalXmltvStatus();
                    }
                } else if (!payload.isMember("sources") ||
                           !payload["sources"].isArray() ||
                           payload["sources"].size() > 32U) {
                    res.result(http::status::bad_request);
                    result["result"] = "error";
                    result["error"] = "Expected XMLTV sources array (up to 32)";
                } else {
                    std::set<std::string> ids;
                    std::vector<XmltvSourceConfig> sources;
                    std::string validationError;
                    for (const auto& entry : payload["sources"]) {
                        if (!entry.isObject()) {
                            validationError = "XMLTV source must be an object"; break;
                        }
                        XmltvSourceConfig cfg = XmltvSourceConfig::fromJson(entry);
                        if (cfg.id.empty() || cfg.id.size() > 64U ||
                            !std::all_of(cfg.id.begin(), cfg.id.end(), [](unsigned char c) {
                                return std::isalnum(c) || c == '-' || c == '_';
                            }) || !ids.insert(cfg.id).second) {
                            validationError = "Invalid or duplicate XMLTV source ID"; break;
                        }
                        if (cfg.url.size() > 2048U ||
                            (cfg.url.rfind("https://", 0) != 0 &&
                             cfg.url.rfind("http://", 0) != 0)) {
                            validationError = "XMLTV source URL must use HTTP(S)"; break;
                        }
                        sources.push_back(std::move(cfg));
                    }
                    if (!validationError.empty()) {
                        res.result(http::status::bad_request);
                        result["result"] = "error";
                        result["error"] = validationError;
                    } else {
                        const auto previous = configManager.config.xmltvSources;
                        configManager.config.xmltvSources = std::move(sources);
                        if (!configManager.save()) {
                            configManager.config.xmltvSources = previous;
                            res.result(http::status::internal_server_error);
                            result["result"] = "error";
                            result["error"] = "Failed to save XMLTV sources";
                        } else {
                            streamManager.configureExternalXmltvSources();
                            result["result"] = "ok";
                            result["status"] = streamManager.externalXmltvStatus();
                        }
                    }
                }
                Json::StreamWriterBuilder writer;
                res.body() = Json::writeString(writer, result);
            } else if (target == "/api/tile-clipboard/paste") {
                res.set(http::field::content_type, "application/json");
                res.set(http::field::cache_control, "no-store");
                if (apiKeyAttempt ||
                    !(isAuthorized(req) || isPanelSessionAuthorized(req))) {
                    res.result(http::status::forbidden);
                    res.body() = R"({"result":"error","error":"Admin session required"})";
                } else {
                    res.body() = handleTileClipboardPaste(req.body());
                }
            } else if (target == "/api/config/export") {
                res.set(http::field::content_type, "application/json");
                res.body() = handleConfigExport(req.body());
            } else if (target == "/api/config/import") {
                res.set(http::field::content_type, "application/json");
                res.body() = handleConfigImport(req.body());
            } else if (target == "/api/tickers/import-docx") {
                res.set(http::field::content_type, "application/json");
                Json::Value response(Json::objectValue), payload;
                Json::CharReaderBuilder reader;
                std::string parseError;
                std::istringstream input(req.body());
                if (req.body().size() > 3U*1024U*1024U ||
                    !Json::parseFromStream(reader,input,&payload,&parseError) ||
                    !payload.isObject() || !payload["base64"].isString() ||
                    payload["base64"].asString().size() > 2800000U) {
                    res.result(http::status::bad_request);
                    response["error"] = "Invalid or oversized DOCX upload (2 MiB maximum)";
                } else {
                    const std::string bytes=base64Decode(payload["base64"].asString());
                    std::string imported,importError;
                    if(bytes.empty() || !tickerImportDocx(bytes,imported,importError)) {
                        res.result(http::status::unprocessable_entity);
                        response["error"] = importError.empty() ? "Cannot read DOCX" : importError;
                    } else {
                        response["result"] = "ok";
                        response["text"] = imported;
                    }
                }
                Json::StreamWriterBuilder writer;
                res.body() = Json::writeString(writer,response);
            } else if (target == "/api/graphics/import-gif") {
                res.set(http::field::content_type,"application/json");
                res.set(http::field::cache_control,"no-store");
                Json::Value reply(Json::objectValue);
                if(apiKeyAttempt||!(isAuthorized(req)||isPanelSessionAuthorized(req))||
                   req["X-Requested-With"]!="DVBStreamer5"){
                    res.result(http::status::forbidden);reply["error"]="Admin required";
                }else{
                    try{
                        reply=dvbstreamer5::media::graphics::gif::decode(req.body());
                        reply["result"]="ok";
                    }catch(const std::exception& e){
                        res.result(http::status::bad_request);reply["error"]=e.what();
                    }
                }
                Json::StreamWriterBuilder writer;writer["indentation"]="";
                res.body()=Json::writeString(writer,reply);
            } else if (target == "/api/hardware-ci/slot-policy") {
                res.set(http::field::content_type,"application/json");res.set(http::field::cache_control,"no-store");
                Json::Value input,reply(Json::objectValue);Json::CharReaderBuilder reader;std::string error;
                reader["rejectDupKeys"]=true;reader["failIfExtra"]=true;
                std::istringstream body(req.body());
                if(apiKeyAttempt||!isPanelSessionAuthorized(req)||req["X-Requested-With"]!="DVBStreamer5"){
                    res.result(http::status::forbidden);reply["error"]="Active administrator panel session required";
                }else if(req.body().size()>65536||!Json::parseFromStream(reader,body,&input,&error)||!input.isObject()||!input["action"].isString()){
                    res.result(http::status::bad_request);reply["error"]="Invalid slot policy request";
                }else if(input["action"].asString()=="read")reply=configManager.hardwareCiPolicySnapshot();
                else if(input["action"].asString()=="save"){
                    if(!input["maintenance_confirmed"].isBool()||!input["maintenance_confirmed"].asBool()||!input["expected"].isArray()){
                        res.result(http::status::bad_request);reply["error"]="Explicit confirmation and previous snapshot required";
                    }else if(!configManager.saveHardwareCiPolicy(input["entries"],input["expected"],error)){
                        res.result(http::status::bad_request);reply["error"]=error;
                    }else reply=configManager.hardwareCiPolicySnapshot();
                }else{res.result(http::status::bad_request);reply["error"]="Unknown action";}
                Json::StreamWriterBuilder writer;res.body()=Json::writeString(writer,reply);
            } else if (target == "/api/hardware-ci/history") {
                res.set(http::field::content_type,"application/json");res.set(http::field::cache_control,"no-store");
                Json::Value input,reply(Json::objectValue);Json::CharReaderBuilder reader;std::string error;
                std::istringstream body(req.body());
                if(apiKeyAttempt||!isPanelSessionAuthorized(req)||req["X-Requested-With"]!="DVBStreamer5"){
                    res.result(http::status::forbidden);reply["error"]="Active administrator panel session required";
                }else if(req.body().size()>1024||!Json::parseFromStream(reader,body,&input,&error)||!input.isObject()||!input["hours"].isUInt()||
                    (input["hours"].asUInt()!=24&&input["hours"].asUInt()!=168&&input["hours"].asUInt()!=720)){
                    res.result(http::status::bad_request);reply["error"]="Select 24, 168 or 720 hours";
                }else{using dvbstreamer5::media::hardware_ci::CamArchive;reply=CamArchive::instance().report(input["hours"].asUInt(),CamArchive::wall());}
                Json::StreamWriterBuilder writer;res.body()=Json::writeString(writer,reply);
            } else if (target == "/api/hardware-ci/compatibility") {
                res.set(http::field::content_type,"application/json");res.set(http::field::cache_control,"no-store");
                Json::Value reply(Json::objectValue);
                if(apiKeyAttempt||!isPanelSessionAuthorized(req)||req["X-Requested-With"]!="DVBStreamer5"){
                    res.result(http::status::forbidden);reply["error"]="Active administrator panel session required";
                }else if(req.body().size()>1024){
                    res.result(http::status::bad_request);reply["error"]="Request too large";
                }else reply=dvbstreamer5::media::hardware_ci::StreamCam::compatibilityReport();
                Json::StreamWriterBuilder writer;res.body()=Json::writeString(writer,reply);
            } else if (target == "/api/hardware-ci/qualification") {
                res.set(http::field::content_type,"application/json");res.set(http::field::cache_control,"no-store");
                Json::Value input,reply(Json::objectValue);Json::CharReaderBuilder reader;std::string error;
                reader["rejectDupKeys"]=true;reader["failIfExtra"]=true;std::istringstream body(req.body());
                if(apiKeyAttempt||!isPanelSessionAuthorized(req)||req["X-Requested-With"]!="DVBStreamer5"){
                    res.result(http::status::forbidden);reply["error"]="Active administrator panel session required";
                }else if(req.body().size()>1024||!Json::parseFromStream(reader,body,&input,&error)||!input.isObject()||!input["action"].isString()){
                    res.result(http::status::bad_request);reply["error"]="Invalid qualification request";
                }else{
                    using dvbstreamer5::media::hardware_ci::CamQualification;auto& q=CamQualification::instance();auto now=CamQualification::clock();
                    auto action=input["action"].asString();
                    if(action=="start"&&input["duration_seconds"].isUInt()&&CamQualification::validDuration(input["duration_seconds"].asUInt())){
                        if(!q.start(input["duration_seconds"].asUInt(),now)){res.result(http::status::conflict);reply["error"]="Qualification already running";}else reply=q.report(now);
                    }else if(action=="stop"){q.stop(now);reply=q.report(now);}
                    else if(action=="read")reply=q.report(now);
                    else{res.result(http::status::bad_request);reply["error"]="Invalid qualification action or duration";}
                }
                Json::StreamWriterBuilder writer;res.body()=Json::writeString(writer,reply);
            } else if (target == "/api/hardware-ci/monitoring") {
                res.set(http::field::content_type,"application/json");res.set(http::field::cache_control,"no-store");
                Json::Value reply(Json::objectValue);
                if(apiKeyAttempt||!isPanelSessionAuthorized(req)||req["X-Requested-With"]!="DVBStreamer5"){
                    res.result(http::status::forbidden);reply["error"]="Active administrator panel session required";
                }else if(req.body().size()>1024){
                    res.result(http::status::bad_request);reply["error"]="Request too large";
                }else {reply=dvbstreamer5::media::hardware_ci::StreamCam::monitoringReport();reply["incidents"]=dvbstreamer5::media::hardware_ci::CamIncidents::instance().report();}
                Json::StreamWriterBuilder writer;res.body()=Json::writeString(writer,reply);
            } else if (target == "/api/hardware-ci/allocation/status") {
                res.set(http::field::content_type,"application/json");res.set(http::field::cache_control,"no-store");
                Json::Value reply(Json::objectValue);
                if(apiKeyAttempt||!isPanelSessionAuthorized(req)||req["X-Requested-With"]!="DVBStreamer5"){
                    res.result(http::status::forbidden);reply["error"]="Active administrator panel session required";
                }else if(req.body().size()>1024){
                    res.result(http::status::bad_request);reply["error"]="Request too large";
                }else reply=dvbstreamer5::media::hardware_ci::StreamCam::allocationStatus();
                Json::StreamWriterBuilder writer;res.body()=Json::writeString(writer,reply);
            } else if (target == "/api/hardware-ci/allocation/recommend") {
                res.set(http::field::content_type,"application/json");
                res.set(http::field::cache_control,"no-store");
                Json::Value input,reply(Json::objectValue);Json::CharReaderBuilder reader;std::string error;
                std::istringstream body(req.body());
                if(apiKeyAttempt||!isPanelSessionAuthorized(req)||req["X-Requested-With"]!="DVBStreamer5"){
                    res.result(http::status::forbidden);reply["error"]="Active administrator panel session required";
                }else if(req.body().size()>4096||!Json::parseFromStream(reader,body,&input,&error)||
                    !input.isObject()||!input["adapter"].isInt()||input["adapter"].asInt()<0||input["adapter"].asInt()>255||
                    !input["sid"].isUInt()||input["sid"].asUInt()==0||input["sid"].asUInt()>65535||
                    !input["tune_key"].isString()||input["tune_key"].asString().empty()||input["tune_key"].asString().size()>1024||
                    !input["caids"].isArray()||input["caids"].empty()||input["caids"].size()>64){
                    res.result(http::status::bad_request);reply["error"]="Invalid allocation request";
                }else{
                    std::vector<std::uint16_t> caids;bool valid=true;
                    for(const auto& id:input["caids"]){
                        if(!id.isUInt()||id.asUInt()==0||id.asUInt()>65535){valid=false;break;}
                        caids.push_back(static_cast<std::uint16_t>(id.asUInt()));
                    }
                    if(!valid){res.result(http::status::bad_request);reply["error"]="Invalid CAID";}
                    else reply=dvbstreamer5::media::hardware_ci::StreamCam::recommendCam(input["adapter"].asInt(),input["tune_key"].asString(),static_cast<std::uint16_t>(input["sid"].asUInt()),caids);
                }
                Json::StreamWriterBuilder writer;res.body()=Json::writeString(writer,reply);
            } else if (target == "/api/hardware-ci/mmi/command") {
                res.set(http::field::content_type,"application/json");
                res.set(http::field::cache_control,"no-store");
                Json::Value input,reply(Json::objectValue);
                Json::CharReaderBuilder reader;std::string error;
                std::istringstream body(req.body());
                if(apiKeyAttempt||!isPanelSessionAuthorized(req)||
                   req["X-Requested-With"]!="DVBStreamer5"){
                    res.result(http::status::forbidden);reply["error"]="Active administrator panel session required";
                }else if(req.body().size()>1024||!Json::parseFromStream(reader,body,&input,&error)||
                    !input.isObject()||!input["adapter"].isInt()||!input["device"].isInt()||!input["slot"].isInt()||
                    input["adapter"].asInt()<0||input["adapter"].asInt()>255||
                    input["device"].asInt()<0||input["device"].asInt()>255||
                    input["slot"].asInt()<0||input["slot"].asInt()>31||
                    !input["revision"].isString()||!input["action"].isString()||input.isMember("answer")||input.isMember("pin")){
                    res.result(http::status::bad_request);reply["error"]="Invalid command; PIN input not enabled";
                }else{
                    using namespace dvbstreamer5::media::hardware_ci;
                    MmiCommand cmd;const auto revision=input["revision"].asString();const auto action=input["action"].asString();
                    bool valid=!revision.empty()&&revision.size()<=20&&std::all_of(revision.begin(),revision.end(),[](char c){return c>='0'&&c<='9';});
                    if(valid){try{cmd.revision=std::stoull(revision);}catch(...){valid=false;}}
                    if(action=="enter")cmd.action=ServiceController::MmiAction::Enter;
                    else if(action=="close")cmd.action=ServiceController::MmiAction::Close;
                    else if(action=="cancel")cmd.action=ServiceController::MmiAction::Cancel;
                    else if(action=="choose"&&input["choice"].isUInt()&&input["choice"].asUInt()<=255){
                        cmd.action=ServiceController::MmiAction::Choose;cmd.choice=input["choice"].asUInt();
                    }else valid=false;
                    std::uint64_t id=0;
                    if(!valid){res.result(http::status::bad_request);reply["error"]="Invalid MMI action or revision";}
                    else if(!StreamCam::remoteMmiCommand(input["adapter"].asInt(),input["device"].asInt(),input["slot"].asUInt(),std::move(cmd),id)){
                        res.result(http::status::conflict);reply["error"]="MMI disabled, busy or stale revision";
                    }else{res.result(http::status::accepted);reply["request_id"]=std::to_string(id);reply["result"]="queued";}
                }
                Json::StreamWriterBuilder writer;res.body()=Json::writeString(writer,reply);
            } else if (target == "/api/hardware-ci/mmi/status") {
                res.set(http::field::content_type,"application/json");
                res.set(http::field::cache_control,"no-store");
                Json::Value input,reply(Json::objectValue);
                Json::CharReaderBuilder reader;std::string error;
                std::istringstream body(req.body());
                if(apiKeyAttempt||!isPanelSessionAuthorized(req)||
                   req["X-Requested-With"]!="DVBStreamer5"){
                    res.result(http::status::forbidden);reply["error"]="Active administrator panel session required";
                }else if(req.body().size()>1024||!Json::parseFromStream(reader,body,&input,&error)||
                    !input.isObject()||!input["adapter"].isInt()||!input["device"].isInt()||!input["slot"].isInt()||
                    input["adapter"].asInt()<0||input["adapter"].asInt()>255||
                    input["device"].asInt()<0||input["device"].asInt()>255||
                    input["slot"].asInt()<0||input["slot"].asInt()>31){
                    res.result(http::status::bad_request);reply["error"]="Invalid CI slot indexes";
                }else{
                    reply=dvbstreamer5::media::hardware_ci::StreamCam::remoteMmiStatus(input["adapter"].asInt(),input["device"].asInt(),input["slot"].asUInt());
                }
                Json::StreamWriterBuilder writer;res.body()=Json::writeString(writer,reply);
            } else if (target == "/api/hardware-ci/probe") {
                res.set(http::field::content_type,"application/json");
                res.set(http::field::cache_control,"no-store");
                Json::Value input,reply(Json::objectValue);
                Json::CharReaderBuilder reader;std::string error;
                std::istringstream body(req.body());
                if(apiKeyAttempt||!(isAuthorized(req)||isPanelSessionAuthorized(req))||
                   req["X-Requested-With"]!="DVBStreamer5"){
                    res.result(http::status::forbidden);reply["error"]="Admin required";
                }else if(req.body().size()>1024||!Json::parseFromStream(reader,body,&input,&error)||
                    !input.isObject()||!input["maintenance_confirmed"].isBool()||!input["maintenance_confirmed"].asBool()||
                    !input["adapter"].isInt()||!input["device"].isInt()||
                    input["adapter"].asInt()<0||input["adapter"].asInt()>255||
                    input["device"].asInt()<0||input["device"].asInt()>255){
                    res.result(http::status::bad_request);reply["error"]="Explicit maintenance confirmation and device indexes required";
                }else{
                    reply=dvbstreamer5::media::hardware_ci::probe(input["adapter"].asInt(),input["device"].asInt());
                }
                Json::StreamWriterBuilder writer;res.body()=Json::writeString(writer,reply);
            } else if (target == "/api/graphics/save") {
                res.set(http::field::content_type,"application/json");
                res.set(http::field::cache_control,"no-store");
                Json::Value reply(Json::objectValue),entry;
                Json::CharReaderBuilder reader;std::string error;
                std::istringstream input(req.body());
                if(apiKeyAttempt||!(isAuthorized(req)||isPanelSessionAuthorized(req))||
                   req["X-Requested-With"]!="DVBStreamer5"){
                    res.result(http::status::forbidden);reply["error"]="Admin required";
                }else if(req.body().size()>1024U*1024U||
                         !Json::parseFromStream(reader,input,&entry,&error)){
                    res.result(http::status::bad_request);reply["error"]="Invalid graphics request";
                }else if(!configManager.saveBroadcastGraphics(entry,error)){
                    res.result(http::status::bad_request);reply["error"]=error;
                }else reply["result"]="ok";
                Json::StreamWriterBuilder writer;res.body()=Json::writeString(writer,reply);
            } else if (target == "/api/tickers/save") {
                res.set(http::field::content_type, "application/json");
                Json::Value response(Json::objectValue), payload;
                Json::CharReaderBuilder reader;
                std::string parseError;
                std::istringstream input(req.body());
                if (req.body().size() > 1024U*1024U ||
                    !Json::parseFromStream(reader, input, &payload, &parseError) ||
                    !payload.isObject() || !payload["entries"].isArray()) {
                    res.result(http::status::bad_request);
                    response["error"] = "Invalid ticker request";
                } else {
                    const auto& entries = payload["entries"];
                    std::string error;
                    if (!dvbstreamer5::media::ticker::TickerOverlay::validate(entries, error)) {
                        res.result(http::status::bad_request);
                        response["error"] = error;
                    } else {
                        // Previously saved tickers may reference a channel
                        // that was deleted/renamed after the initial save.
                        // Keep those records unchanged as archived settings;
                        // forbid creating or modifying unknown channel IDs.
                        const Json::Value savedEntries = configManager.tickerOverlaysSnapshot();
                        unsigned int archivedCount = 0U;
                        for (const auto& entry : entries) {
                            const std::string id = entry["stream_id"].asString();
                            bool found = false;
                            for (const auto& cfg : configManager.config.streams) {
                                if (cfg.id == id) {
                                    found = true;
                                    break;
                                }
                            }
                            if (found) continue;
                            bool preserved = false;
                            for (const auto& old : savedEntries) {
                                if (old["stream_id"].asString() == id && old == entry) {
                                    preserved = true;
                                    ++archivedCount;
                                    break;
                                }
                            }
                            if (!preserved) {
                                error = "Ticker references unknown stream: " + id;
                                break;
                            }
                        }
                        if (!error.empty()) {
                            res.result(http::status::bad_request);
                            response["error"] = error;
                        } else {
                            if (!configManager.saveTickerOverlays(entries,error)) {
                                res.result(http::status::internal_server_error);
                                response["error"] = "Cannot save ticker-overlays.json: " + error;
                            } else {
                                dvbstreamer5::media::ticker::TickerOverlay::instance().configure(entries);
                                response["result"] = "ok";
                                response["saved_file"] = "ticker-overlays.json";
                                response["archived_count"] = archivedCount;
                                response["note"] = "Ticker metadata applied live; a first-time switch from zero-copy to CPU-frame overlay may cause a short video decoder reinitialization without restarting the tile.";
                            }
                        }
                    }
                }
                Json::StreamWriterBuilder writer;
                res.body() = Json::writeString(writer, response);
            } else if (target=="/api/cluster/routing/save") {
                res.set(http::field::content_type,"application/json");
                const auto requestedWith=req.find("X-Requested-With");
                if(apiKeyAttempt ||
                   !(isAuthorized(req)||isPanelSessionAuthorized(req)) ||
                   requestedWith==req.end() ||
                   requestedWith->value()!="DVBStreamer5"){
                    res.result(http::status::forbidden);
                    res.body()=R"({"error":"Panel login required to edit cluster routing"})";
                }else{
                    res.body()=clusterRoutingSettings(req.body());
                }
            } else if (target == "/api/cluster/add" ||
                       target == "/api/cluster/delete") {
                res.set(http::field::content_type,"application/json");
                const auto requestedWith=req.find("X-Requested-With");
                if(apiKeyAttempt || !(isAuthorized(req)||isPanelSessionAuthorized(req)) ||
                   requestedWith==req.end() || requestedWith->value()!="DVBStreamer5"){
                    res.result(http::status::forbidden);
                    res.body()=R"({"error":"Panel login and same-origin request required"})";
                }else{
                    res.body()=clusterPeerChange(req.body(),target=="/api/cluster/delete");
                }
            } else if (target == "/api/save-config") {
                res.set(http::field::content_type, "application/json");
                res.body() = handleSaveConfig(req.body());
            } else if (target == "/api/mpts/save") {
                res.set(http::field::content_type, "application/json");
                res.body() = handleMptsSave(req.body());
            } else if (target == "/api/mpts/action") {
                res.set(http::field::content_type, "application/json");
                res.body() = handleMptsAction(req.body());
            } else if (target == "/api/start-stream") {
                res.set(http::field::content_type, "application/json");
                res.body() = handleStartStream(req.body());
            } else if (target == "/api/stop-stream") {
                res.set(http::field::content_type, "application/json");
                res.body() = handleStopStream(req.body());
            } else if (target == "/api/update/install") {
                res.set(http::field::content_type, "application/json");
                // Accept the same administrator logins as the web panel:
                // session cookie or HTTP Basic. Never allow an API key to
                // authorize executable installation.
                const auto requestedWith = req.find("X-Requested-With");
                const bool panelAdminAuthenticated =
                    isPanelSessionAuthorized(req) || isAuthorized(req);
                if (apiKeyAttempt || !panelAdminAuthenticated ||
                    requestedWith == req.end() ||
                    requestedWith->value() != "DVBStreamer5") {
                    res.result(http::status::forbidden);
                    res.body() = R"({"result":"error","error":"Panel login and same-origin request required"})";
                } else {
                    // nohup does not escape the systemd service's process cgroup.
                    // A separate transient service survives systemctl stop of
                    // dvbstreamer5.service inside the bundle installer.
                    const auto updateRunId =
                        std::chrono::steady_clock::now().time_since_epoch().count();
                    Json::Value request;
                    Json::CharReaderBuilder jsonReader;
                    std::string jsonError;
                    std::istringstream requestStream(req.body());
                    if (!Json::parseFromStream(jsonReader, requestStream,
                                               &request, &jsonError) || !request.isObject()) {
                        res.result(http::status::bad_request);
                        res.body() = R"({"result":"error","error":"Invalid update request"})";
                    } else {
                        const std::string mode = request.get("mode", "current").asString();
                        const int requestedPort = request.get("port", 0).asInt();
                        const char* instanceEnv = std::getenv("DVBSTREAMER5_INSTANCE_ID");
                        const std::string instance = instanceEnv ? instanceEnv : "";
                        const bool validInstance = instance.size() <= 32 &&
                            std::all_of(instance.begin(), instance.end(), [](unsigned char c) {
                                return std::isalnum(c) || c == '_' || c == '-';
                            });
                        if ((mode != "current" && mode != "new") ||
                            (mode == "new" && (requestedPort < 1024 || requestedPort > 65535)) ||
                            !validInstance) {
                            res.result(http::status::bad_request);
                            res.body() = R"({"result":"error","error":"Invalid update mode or port"})";
                        } else {
                            const std::string updaterPath = dvbInstanceRoot() + "/updater.sh";
                            const std::string action = mode == "new" ? "install-new" :
                                (instance.empty() ? "install-current" : "install-instance");
                            // Each positional parameter must be separated from VERSION.
                            // Previously mode=new generated 10.8.6219001 rather than
                            // 10.8.621 9001 and failed with "Invalid instance argument".
                            const std::string argument = mode == "new" ?
                                " " + std::to_string(requestedPort) :
                                (instance.empty() ? "" : " " + instance);
                            const std::string command =
                                "/usr/bin/systemd-run --no-block --unit=dvbstreamer5-update-" +
                                std::to_string(updateRunId) +
                                " --description='DVBStreamer5 binary update' "
                                "/bin/bash -c 'exec /bin/bash " + updaterPath + " " +
                                action + " " + std::string(kProgramVersion) + argument +
                                " >>/var/log/dvbstreamer5-update.log 2>&1'";
                            const int rc = std::system(command.c_str());
                            if (rc != 0) {
                                res.result(http::status::service_unavailable);
                                res.body() = R"({"result":"error","error":"Unable to start independent systemd update worker"})";
                            } else {
                                res.body() = R"({"result":"started"})";
                            }
                        }
                    }
                }
            } else if (target == "/api/instance/uninstall") {
                res.set(http::field::content_type, "application/json");
                res.set(http::field::cache_control, "no-store");
                // Destructive action: panel authentication only, no API keys.
                // Require a same-origin AJAX header and an explicit typed
                // confirmation bound to this process's own instance.
                const auto requestedWith = req.find("X-Requested-With");
                if (apiKeyAttempt ||
                    !(isPanelSessionAuthorized(req) || isAuthorized(req)) ||
                    requestedWith == req.end() ||
                    requestedWith->value() != "DVBStreamer5") {
                    res.result(http::status::forbidden);
                    res.body() = R"({"result":"error","error":"Administrator panel authentication required"})";
                } else {
                    Json::Value request;
                    Json::CharReaderBuilder parser;
                    std::string parseError;
                    std::istringstream input(req.body());
                    const char* rawInstance = std::getenv("DVBSTREAMER5_INSTANCE_ID");
                    const std::string instance = rawInstance && *rawInstance ?
                        std::string(rawInstance) : "legacy";
                    const bool safeInstance = !instance.empty() && instance.size() <= 32 &&
                        std::all_of(instance.begin(), instance.end(), [](unsigned char c) {
                            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                                   (c >= '0' && c <= '9') || c == '_' || c == '-';
                        });
                    if (!safeInstance ||
                        !Json::parseFromStream(parser, input, &request, &parseError) ||
                        !request.isObject() ||
                        request.get("confirmation", "").asString() != "DELETE" ||
                        request.get("instance", "").asString() != instance) {
                        res.result(http::status::bad_request);
                        res.body() = R"({"result":"error","error":"Instance confirmation mismatch"})";
                    } else {
                        const std::string root = instance == "legacy"
                            ? "/opt/DVBStreamer5" : "/opt/DVBStreamer5-" + instance;
                        const std::string script = root + "/uninstall.sh";
                        // Uninstaller independently verifies the systemd unit
                        // owns its directory. Do not target arbitrary paths.
                        if (!std::filesystem::is_regular_file(script)) {
                            res.result(http::status::service_unavailable);
                            res.body() = R"({"result":"error","error":"Instance uninstaller not found"})";
                        } else {
                            const auto nonce = std::chrono::steady_clock::now()
                                .time_since_epoch().count();
                            const std::string command =
                                "/usr/bin/systemd-run --quiet --no-block --on-active=2s "
                                "--unit=dvbstreamer5-uninstall-" + std::to_string(nonce) +
                                " /bin/bash " + script + " --purge-config";
                            const int rc = std::system(command.c_str());
                            if (rc != 0) {
                                res.result(http::status::service_unavailable);
                                res.body() = R"({"result":"error","error":"Unable to schedule instance uninstallation"})";
                            } else {
                                res.body() = R"({"result":"scheduled"})";
                            }
                        }
                    }
                }
            } else if (target == "/api/restart-program") {
                res.set(http::field::content_type, "application/json");
                // Program restart is a privileged system operation. API keys
                // for stream sessions must not authorize it, even if their
                // scope expands in future revisions.
                if (apiKeyAttempt ||
                    !(isPanelSessionAuthorized(req) || isAuthorized(req))) {
                    res.result(http::status::forbidden);
                    res.body() = R"({"result":"error","error":"Panel login required to restart DVBStreamer5"})";
                } else {
                    std::string restartError;
                    if (!handleRestartProgram(&restartError)) {
                        res.result(http::status::service_unavailable);
                        Json::Value failure(Json::objectValue);
                        failure["result"] = "error";
                        failure["error"] = restartError;
                        Json::StreamWriterBuilder writer;
                        res.body() = Json::writeString(writer, failure);
                    } else {
                        res.body() = R"({"result":"restarting","scheduled":true,"delay_s":2})";
                    }
                }
            } else if (target == "/api/delete-stream") {
              handleDeleteStream(req.body());
              res.set(http::field::content_type, "application/json");
              res.body() = "{\"result\": \"ok\"}";
            } else if (target == "/api/save-subscribers") {
                handleSaveSubscribers(req.body());
                res.set(http::field::content_type, "application/json");
                res.body() = "{\"result\": \"ok\"}";
            } else if (target.rfind("/api/upload-backup-file", 0) == 0) {
                res.set(http::field::content_type, "application/json");
                res.body() = handleUploadBackupFile(target, req.body());
            } else if (target == "/api/delete-backup-file") {
                res.set(http::field::content_type, "application/json");
                res.body() = handleDeleteBackupFile(req.body());
            } else if (target == "/api/reset-subscriber") {
              handleResetSubscriber(req.body());
              res.set(http::field::content_type, "application/json");
              res.body() = "{\"result\": \"ok\"}";
            } else if (target == "/api/block-stream-client") {
              handleBlockStreamClient(req.body(), true);
              res.set(http::field::content_type, "application/json");
              res.body() = R"json({"result":"ok"})json";
            } else if (target == "/api/unblock-stream-client") {
              handleBlockStreamClient(req.body(), false);
              res.set(http::field::content_type, "application/json");
              res.body() = R"json({"result":"ok"})json";
            } else if (target == "/api/cam-client-settings") {
                res.set(http::field::content_type, "application/json");
                res.body() = handleCamClientSettings(req.body());
            } else if (target == "/api/dvb-signal") {
                res.set(http::field::content_type, "application/json");
                res.body() = handleDvbTune(req.body(), false);
            } else if (target == "/api/dvb-scan") {
                res.set(http::field::content_type, "application/json");
                res.body() = handleDvbTune(req.body(), true);
            } else if (target == "/api/dvb-transponder/edit") {
                res.set(http::field::content_type, "application/json");
                const auto requestedWith=req.find("X-Requested-With");
                if(apiKeyAttempt ||
                   !(isAuthorized(req)||isPanelSessionAuthorized(req)) ||
                   requestedWith==req.end() ||
                   requestedWith->value()!="DVBStreamer5"){
                    res.result(http::status::forbidden);
                    res.body()=R"({"result":"error","error":"Administrator session required"})";
                }else{
                    res.body()=handleDvbTransponderEdit(req.body());
                }
            } else if (target == "/api/dvb-add-channels") {
                res.set(http::field::content_type, "application/json");
                res.body() = handleDvbAddChannels(req.body());
            } else {
                res.result(http::status::not_found);
                res.body() = "Not Found";
            }
        } else {
            res.result(http::status::method_not_allowed);
            res.body() = "Method Not Allowed";
        }

        res.content_length(res.body().size());
        res.keep_alive(hlsKeepAlive);
        http::write(socket, res);
        if(hlsKeepAlive)
            scheduleHlsKeepAlive(std::move(socket),buffered,hlsRequests+1);
        return;
    } catch (const std::exception& ex) {
        const std::string message = ex.what();
        if (message.find("bad method") != std::string::npos) {
            std::cerr << "HTTP non-HTTP request ignored on web port: " << message << std::endl;
        } else {
            std::cerr << "HTTP session failed: " << message << std::endl;
        }
        return;
    }
}

std::string HttpServer::clientIpForRequest(
    const tcp::socket& socket,const http::request<http::string_body>& req) const {
    boost::system::error_code error;
    const auto remote=socket.remote_endpoint(error);
    if(error)return {};
    const auto real=req.find("X-Real-IP");
    return dvbstreamer5::http_security::effectiveClientIp(
        remote.address().to_string(),
        real==req.end()?std::string{}:std::string(real->value()),
        trustLocalProxyIp_.load(std::memory_order_relaxed));
}

std::string HttpServer::createPanelSession() {
    std::array<unsigned char, 32U> random{};
    if (RAND_bytes(random.data(), static_cast<int>(random.size())) != 1)
        return {};
    const char* digits = "0123456789abcdef";
    std::string token;
    token.reserve(random.size() * 2U);
    for (unsigned char value : random) {
        token.push_back(digits[value >> 4U]);
        token.push_back(digits[value & 15U]);
    }
    std::lock_guard<std::mutex> lock(panelSessionsMutex_);
    const auto now = std::chrono::steady_clock::now();
    for (auto it = panelSessions_.begin(); it != panelSessions_.end();) {
        if (it->second <= now) it = panelSessions_.erase(it);
        else ++it;
    }
    // Keep the session registry bounded under repeated logins.
    if (panelSessions_.size() >= 256U) panelSessions_.clear();
    panelSessions_[token] = now + std::chrono::hours(12);
    return token;
}
bool HttpServer::isPanelSessionAuthorized(
    const http::request<http::string_body>& req) const {
    const auto token = panelCookieValue(req, "dvbstreamer5_panel_session");
    if (token.size() != 64U || !std::all_of(token.begin(), token.end(),
           [](unsigned char c) { return (c >= '0' && c <= '9') ||
                                         (c >= 'a' && c <= 'f'); }))
        return false;
    std::lock_guard<std::mutex> lock(panelSessionsMutex_);
    const auto it = panelSessions_.find(token);
    return it != panelSessions_.end() &&
           std::chrono::steady_clock::now() < it->second;
}
void HttpServer::revokePanelSession(
    const http::request<http::string_body>& req) {
    const auto token = panelCookieValue(req, "dvbstreamer5_panel_session");
    if (token.empty()) return;
    std::lock_guard<std::mutex> lock(panelSessionsMutex_);
    panelSessions_.erase(token);
}

bool HttpServer::requiresAuthentication(const std::string& target) const {
    // XMLTV and output playlists are IPTV-client sidecars, not control APIs.
    // Individual channel visibility is checked against subscriber/IP filtering
    // when the sidecar response is built.
    if (target == "/epg.xml" || target == "/epg.xml.gz" ||
        target == "/playlist.m3u") return false;
    // Control-panel preview endpoints must never become public via a channel
    // whose HLS public name collides with the first URL segment ('api').
    if (target.rfind("/api/", 0) == 0) return true;
    if (target.rfind("/cluster/watch/",0)==0) return false;
    std::string hlsId, hlsFile;
    const bool hlsTarget = resolveHlsTarget(configManager.config.streams, target, hlsId, hlsFile);
    std::string httpMpegTsId;
    const bool httpMpegTsTarget = resolveHttpMpegTsTarget(configManager.config.streams, target, httpMpegTsId);
    return target != "/health" &&
           !httpMpegTsTarget &&
           !hlsTarget;
}

bool HttpServer::isAuthorized(const http::request<http::string_body>& req) const {
    const auto auth = req.find(http::field::authorization);
    if (auth == req.end()) {
        return false;
    }

    const std::string header(auth->value());
    const std::string prefix = "Basic ";
    if (header.size() <= prefix.size() || !boost::algorithm::istarts_with(header, prefix)) {
        return false;
    }

    const std::string decoded = base64Decode(header.substr(prefix.size()));
    const auto separator = decoded.find(':');
    if (separator == std::string::npos) {
        return false;
    }

    const std::string login = decoded.substr(0, separator);
    const std::string password = decoded.substr(separator + 1);
    return constantTimeEquals(login, configManager.config.login) &&
           constantTimeEquals(password, configManager.config.password);
}

bool HttpServer::isClientAllowedForStream(const std::string& streamId, const std::string& clientIp) const {
  const std::string normalizedClientIp = normalizeIpAddress(clientIp);
  if (streamId.empty() || normalizedClientIp.empty()) {
    return false;
  }
  if (std::find(configManager.subscribers.blockedIps.begin(), configManager.subscribers.blockedIps.end(), normalizedClientIp) !=
      configManager.subscribers.blockedIps.end()) {
    return false;
  }
  if (!configManager.subscribers.filteringEnabled) {
    return true;
  }
  for (const auto& subscriber : configManager.subscribers.subscribers) {
    const std::string primaryIp = normalizeIpAddress(subscriber.primaryIp);
    const std::string backupIp = normalizeIpAddress(subscriber.backupIp);
    const bool ipMatches = subscriber.enabled &&
      (normalizedClientIp == primaryIp || (!backupIp.empty() && normalizedClientIp == backupIp));
    const bool streamMatches = std::find(subscriber.streamIds.begin(), subscriber.streamIds.end(), streamId) != subscriber.streamIds.end();
    if (ipMatches && streamMatches) {
      return true;
    }
  }
  return false;
}

bool HttpServer::isStreamClientAllowed(const tcp::socket& socket, const std::string& target,
                                       const http::request<http::string_body>& request) const {
  const std::string clientIp = clientIpForRequest(socket,request);
  if (clientIp.empty())return false;
  std::string streamId;
  resolveHttpMpegTsTarget(configManager.config.streams, target, streamId);
  if (streamId.empty()) {
    std::string fileName;
    resolveHlsTarget(configManager.config.streams, target, streamId, fileName);
  }
  if (dvbstreamer5::stream_auth::enabled(configManager.config,streamId)) {
    const auto q=target.find('?');
    const auto agent=request.find(http::field::user_agent);
    const auto host=request.find(http::field::host);
    std::string hlsId,hlsFile;
    const std::string protocol=resolveHlsTarget(configManager.config.streams,
        target,hlsId,hlsFile)?"hls":"http";
    return dvbstreamer5::stream_auth::SessionRegistry::instance().check(
        configManager.config,streamId,clientIp,protocol,
        q==std::string::npos?target:target.substr(0,q),
        agent==request.end()?"":std::string(agent->value()),
        host==request.end()?"":std::string(host->value()),
        q==std::string::npos?"":target.substr(q+1));
  }
  // Backend mode overrides local allow/deny subscriber IP lists.
  return isClientAllowedForStream(streamId,clientIp);
}

void HttpServer::writeUnauthorized(http::response<http::string_body>& res) const {
    res.result(http::status::unauthorized);
    res.set(http::field::www_authenticate, "Basic realm=\"DVBStreamer5\"");
    res.set(http::field::content_type, "text/plain; charset=UTF-8");
    res.body() = "Unauthorized";
}

std::set<int> HttpServer::configuredHttpPorts() const {
    std::set<int> ports;
    if (configManager.config.httpPort > 0 && configManager.config.httpPort <= 65535) {
        ports.insert(configManager.config.httpPort);
    }
    const int defaultPort = configManager.config.httpPort;
    for (const auto& stream : configManager.config.streams) {
        for (const auto& output : streamOutputs(stream)) {
            const std::string type = normalizedOutputType(output);
            if (type == "http" || type == "hls") {
                const int port = streamHttpPort(output, defaultPort);
                if (port > 0 && port <= 65535) ports.insert(port);
            }
        }
    }
    if (ports.empty()) {
        ports.insert(9000);
    }
    return ports;
}

bool HttpServer::validateHttpPortsForConfig(const AppConfig& config, std::string& error) const {
    error.clear();
    struct Owner { std::string label; std::string protocol; };
    std::map<int, Owner> requested;
    if (config.httpPort > 0 && config.httpPort <= 65535) {
        requested.emplace(config.httpPort, Owner{"Control Panel", "HTTP"});
    }
    for (const auto& stream : config.streams) {
        for (const auto& output : streamOutputs(stream)) {
            const std::string type = normalizedOutputType(output);
            if (type != "http" && type != "hls") continue;
            const int port = streamHttpPort(output, config.httpPort);
            if (port <= 0 || port > 65535) continue;
            const std::string label = stream.name.empty() ? stream.id : stream.name;
            requested[port] = Owner{label, type == "hls" ? "HLS" : "HTTP"};
        }
    }
    for (const auto& [port, owner] : requested) {
        {
            std::lock_guard<std::mutex> lock(acceptorsMutex);
            const auto current = acceptors.find(port);
            if (current != acceptors.end() && current->second && current->second->is_open()) continue;
        }
        boost::system::error_code ec;
        tcp::acceptor probe(ioContext);
        tcp::endpoint endpoint(tcp::v4(), static_cast<unsigned short>(port));
        probe.open(endpoint.protocol(), ec);
        if (!ec) probe.set_option(boost::asio::socket_base::reuse_address(true), ec);
        if (!ec) probe.bind(endpoint, ec);
        if (probe.is_open()) {
            boost::system::error_code closeEc;
            probe.close(closeEc);
        }
        if (ec) {
            error = owner.protocol + " port " + std::to_string(port) +
                " is unavailable for " + owner.label + ": " + ec.message();
            return false;
        }
    }
    return true;
}

bool HttpServer::bindHttpPorts(const std::set<int>& ports) {
    std::lock_guard<std::mutex> acceptorLock(acceptorsMutex);
    boost::system::error_code ec;
    const uint64_t generation = acceptGeneration.fetch_add(1) + 1;

    for (auto& [port, listener] : acceptors) {
        (void)port;
        if (listener && listener->is_open()) {
            listener->cancel(ec);
            listener->close(ec);
        }
    }

    std::unordered_map<int, std::shared_ptr<tcp::acceptor>> nextAcceptors;
    for (int port : ports) {
        if (port <= 0 || port > 65535) {
            std::cerr << "Invalid HTTP port: " << port << std::endl;
            continue;
        }

        auto listener = std::make_shared<tcp::acceptor>(ioContext);
        tcp::endpoint endpoint(tcp::v4(), static_cast<unsigned short>(port));
        listener->open(endpoint.protocol(), ec);
        if (ec) {
            std::cerr << "HTTP server failed to open port " << port << ": " << ec.message() << std::endl;
            ec.clear();
            continue;
        }
        listener->set_option(boost::asio::socket_base::reuse_address(true), ec);
        if (ec) {
            std::cerr << "HTTP server failed to set reuse_address on port " << port << ": " << ec.message() << std::endl;
            ec.clear();
            continue;
        }
        listener->bind(endpoint, ec);
        if (ec) {
            std::cerr << "HTTP server failed to bind port " << port << ": " << ec.message() << std::endl;
            ec.clear();
            continue;
        }
        listener->listen(boost::asio::socket_base::max_listen_connections, ec);
        if (ec) {
            std::cerr << "HTTP server failed to listen on port " << port << ": " << ec.message() << std::endl;
            ec.clear();
            continue;
        }

        doAccept(listener, port, generation);
        nextAcceptors[port] = std::move(listener);
        std::cerr << "HTTP server listening on port " << port << std::endl;
    }

    const bool primaryBound = nextAcceptors.count(configManager.config.httpPort) > 0;
    acceptors = std::move(nextAcceptors);
    if (!primaryBound) {
        std::cerr << "HTTP server primary port is not listening: " << configManager.config.httpPort << std::endl;
    }
    return primaryBound;
}

void HttpServer::refreshHttpPorts() {
    // V10.8.100: config saves are allowed to be partial and the web UI may
    // issue several of them in quick succession. Rebinding an unchanged
    // listener set closes healthy acceptors and can race the next save into
    // EADDRINUSE. Keep the existing listeners when every requested port is
    // already open; bindHttpPorts() remains the recovery/reconfiguration path
    // when the set really changed or a listener disappeared.
    const auto desiredPorts = configuredHttpPorts();
    boost::asio::post(ioContext, [this, desiredPorts]() {
        {
            std::lock_guard<std::mutex> acceptorLock(acceptorsMutex);
            bool unchanged = acceptors.size() == desiredPorts.size();
            if (unchanged) {
                for (int port : desiredPorts) {
                    const auto found = acceptors.find(port);
                    if (found == acceptors.end() || !found->second || !found->second->is_open()) {
                        unchanged = false;
                        break;
                    }
                }
            }
            if (unchanged) return;
        }
        bindHttpPorts(desiredPorts);
    });
}

