#pragma once

#include <boost/asio.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/core/flat_buffer.hpp>
#include <jsoncpp/json/json.h>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>

#include "ConfigManager.h"
#include "http/HttpSecurityPolicy.h"
#include "http/TlsCertificateModules.h"
#include "StreamManager.h"
#include "http/BillingDiscovery.h"

using tcp = boost::asio::ip::tcp;
namespace http = boost::beast::http;

class HttpServer {
public:
    HttpServer(boost::asio::io_context& ioc, ConfigManager& cfg, StreamManager& sm);
    bool start();

private:
    struct QualitySample {
        int64_t timestamp = 0;
        bool active = false;
        uint64_t inputKbps = 0;
        uint64_t outputKbps = 0;
        uint64_t targetKbps = 0;
        uint64_t inputCcErrors = 0;
        uint64_t outputCcErrors = 0;
        // 203.16: keep cumulative continuity counters alongside the per-history
        // interval deltas. The StreamManager delta fields are ~1-second windows,
        // while quality history is sampled every 30 seconds; storing totals lets
        // us derive the complete CC-error count for every graph interval.
        uint64_t inputCcErrorsTotal = 0;
        uint64_t outputCcErrorsTotal = 0;
        std::string status;
        std::string level;
        std::string message;
    };

    void doAccept(std::shared_ptr<tcp::acceptor> listener, int port, uint64_t generation);
    void handleSession(tcp::socket socket);
    void handleSession(tcp::socket socket,
                       std::shared_ptr<boost::beast::flat_buffer> buffered,
                       unsigned hlsRequestCount);
    void scheduleHlsKeepAlive(tcp::socket socket,
                              std::shared_ptr<boost::beast::flat_buffer> buffered,
                              unsigned hlsRequestCount);
    bool requiresAuthentication(const std::string& target) const;
    bool isAuthorized(const http::request<http::string_body>& req) const;
    bool isPanelSessionAuthorized(const http::request<http::string_body>& req) const;
    std::string createPanelSession();
    std::string clientIpForRequest(const tcp::socket& socket,
                                  const http::request<http::string_body>& req) const;
    void revokePanelSession(const http::request<http::string_body>& req);
    bool isStreamClientAllowed(const tcp::socket& socket, const std::string& target,
                               const http::request<http::string_body>& request) const;
    bool isClientAllowedForStream(const std::string& streamId, const std::string& clientIp) const;
    void writeUnauthorized(http::response<http::string_body>& res) const;
    std::set<int> configuredHttpPorts() const;
    bool bindHttpPorts(const std::set<int>& ports);
    void refreshHttpPorts();
    bool validateHttpPortsForConfig(const AppConfig& config, std::string& error) const;
    std::string listInterfaces();
    std::string systemMetrics();
    std::string systemLoadHistory(uint64_t periodSeconds);
    std::string currentState();
    bool clusterTokenAuthorized(const std::string& token);
    std::string clusterNodeSnapshot();
    std::string clusterPeerConfiguration();
    std::string clusterPeerStatus();
    std::string clusterPeerChange(const std::string& body,bool remove);
    Json::Value clusterChooseStream(const std::string& id,bool hls,const std::string& clientKey);
    std::string clusterRoutingSettings(const std::string& body);
    bool clusterViewerAllowed(const tcp::socket& socket,
           const http::request<http::string_body>& req,
           const std::string& id,bool hls) const;
    std::string qualityHistory(const std::string& target);
    std::string dvbAdapters();
    std::string caManagerStatus();
    std::string handleCamClientSettings(const std::string& body);
    std::string handleDvbTune(const std::string& body, bool scan);
    std::string handleDvbAddChannels(const std::string& body);
    std::string handleDvbTransponderEdit(const std::string& body);
    bool handleHttpStream(tcp::socket& socket, const std::string& target,
                          const std::string& effectiveClientIp = {},
                      const std::string& clientSoftware = {});
    bool serveHlsFile(const tcp::socket& socket, const std::string& target,
                      http::response<http::string_body>& res,
                      std::filesystem::path* directFile = nullptr,
                      const std::string& effectiveClientIp = {},
                      const std::string& clientSoftware = {}, bool publicViewer = true);
    std::string handleConfigExport(const std::string& body = {});
    std::string handleConfigImport(const std::string& body);
    std::string handleTileClipboardExport(const std::string& kind, const std::string& id);
    std::string handleTileClipboardPaste(const std::string& body);
    std::string handleSaveConfig(const std::string& body);
    std::string handleMptsSave(const std::string& body);
    std::string handleMptsAction(const std::string& body);
    std::string listBackupFiles();
    std::string handleUploadBackupFile(const std::string& target, const std::string& body);
    std::string handleDeleteBackupFile(const std::string& body);
    std::string handleStartStream(const std::string& body);
    std::string handleStopStream(const std::string& body);
    bool handleRestartProgram(std::string* error);
    void handleDeleteStream(const std::string& body);
    void handleSaveSubscribers(const std::string& body);
    void handleResetSubscriber(const std::string& body);
    void handleBlockStreamClient(const std::string& body, bool blocked);
    // V174 keeps the existing 300-KB WebUI source untouched. The included
    // implementation is renamed to renderIndexPageBase(), then a small wrapper
    // injects only the per-stream PCR-PLL control and serialization expression.
    std::string renderIndexPageBase();
    std::string renderIndexPage();
    void recordQualitySample(const StreamConfig& cfg, const Json::Value& state);
    void recordAllQualitySamples();
    void resetSystemLoadHistoryOnStartup();
    void recordSystemLoadHistorySample();
    void scheduleQualitySampler();
    void loadQualityHistoryFromDisk();
    void saveQualityHistoryToDisk();

    boost::asio::io_context& ioContext;
    boost::asio::thread_pool sessionPool;
    boost::asio::steady_timer qualityHistoryTimer;
    std::atomic<uint32_t> queuedHttpSessions{0};
    std::unordered_map<int, std::shared_ptr<tcp::acceptor>> acceptors;
    mutable std::mutex acceptorsMutex;
    std::atomic<uint64_t> acceptGeneration{0};
    ConfigManager& configManager;
    mutable std::mutex clusterMutex_;
    mutable std::mutex clusterStatusMutex_;
    Json::Value clusterStatusCache_;
    std::chrono::steady_clock::time_point clusterStatusAt_{};
    bool clusterStatusValid_=false;
    StreamManager& streamManager;
    dvbstreamer5::billing::Module billingDiscovery_;
    mutable std::mutex streamAuthApiKeyMutex_;
    std::string streamAuthApiKeyDigest_;
    std::string streamAuthApiAllowedIps_;
    // Monotonic uptime of this HTTP/control-plane instance, created at startup.
    const std::chrono::steady_clock::time_point startedAt_ =
        std::chrono::steady_clock::now();
    std::mutex qualityMutex;
    std::mutex metricsMutex;
    // Explicit login sessions make Logout work even when a browser caches Basic Auth.
    mutable std::mutex panelSessionsMutex_;
    dvbstreamer5::http_security::LoginThrottle panelLoginThrottle_;
    std::atomic<bool> trustLocalProxyIp_{false};
    std::unordered_map<std::string, std::chrono::steady_clock::time_point>
        panelSessions_;
    const int64_t systemLoadHistoryStartEpoch_ =
        std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::system_clock::now().time_since_epoch()).count();
    // Independent /proc/stat baselines: 30-second disk sampler and 3-second UI.
    std::map<unsigned int, std::pair<std::uint64_t, std::uint64_t>>
        previousHistoryCoreTicks_;
    std::map<unsigned int, std::pair<std::uint64_t, std::uint64_t>>
        previousUiCoreTicks_;
    uint64_t previousUiProcessTicks_ = 0;
    uint64_t previousHistoryProcessTicks_ = 0;
    // Cumulative DRM fdinfo engine runtime (nanoseconds), per GPU and engine.
    std::map<std::string, std::uint64_t> previousUiDrmEngineNs_;
    std::map<std::string, std::uint64_t> previousHistoryDrmEngineNs_;
    // Intel Xe reports GPU busy/total cycles instead of i915 nanoseconds.
    // Keep UI (3s) and history (30s) deltas strictly independent.
    std::map<std::string, std::uint64_t> previousUiDrmBusyCycles_;
    std::map<std::string, std::uint64_t> previousUiDrmTotalCycles_;
    std::map<std::string, std::uint64_t> previousHistoryDrmBusyCycles_;
    std::map<std::string, std::uint64_t> previousHistoryDrmTotalCycles_;
    uint64_t previousHistoryCpuTotal_ = 0;
    uint64_t previousHistoryCpuIdle_ = 0;
    uint64_t previousCpuTotal = 0;
    uint64_t previousCpuIdle = 0;
    std::chrono::steady_clock::time_point previousMetricsSample;
    std::chrono::steady_clock::time_point lastMemoryDiagLog;
    // 202.67: read-only HTTP allocator diagnostics. These counters let MEMORY
    // DIAG distinguish retained media objects from allocator high-water caused
    // by repeatedly building/serializing the large /api/state response.
    std::atomic<uint64_t> httpStateRequestCount{0};
    std::atomic<uint64_t> httpStateResponseBytes{0};
    std::atomic<uint64_t> httpStateLastResponseBytes{0};
    std::atomic<uint64_t> httpMetricsRequestCount{0};
    std::mutex httpDiagMutex;
    std::set<std::thread::id> httpStateWorkerThreads;
    std::map<std::string, std::pair<uint64_t, uint64_t>> previousNetworkBytes;
    std::unordered_map<std::string, std::deque<QualitySample>> qualitySamples;
    std::unordered_map<std::string, int64_t> qualityLastCompaction;
    bool qualitySamplerStarted = false;
    int64_t qualityLastPersist = 0;
};

// V10.8.77: HttpServer.cpp already probes StreamManager::isStreamActive() in
// every private browser-preview path (manifest, HEAD, GET and TS hand-off).
// Redirect only those call sites to the preview-aware probe without changing
// StreamManager::isStreamActive() globally; this lets an idle OnDemand DVB/SAT
// service tune itself before the browser tests whether preview.ts is available.
#define isStreamActive(...) isStreamActiveForHttpPreview(__VA_ARGS__)
