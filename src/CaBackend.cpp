#include "CaBackend.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <filesystem>
#include <iostream>
#include <sstream>

namespace {

std::string lowerAscii(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}
bool validPluginApi(const dvbstreamer5_ca_backend_api_v1* api, std::string& error) {
    if (!api) {
        error = "entry point returned null API";
        return false;
    }
    if (api->abi_version != DVBSTREAMER5_CA_BACKEND_ABI_V1) {
        error = "unsupported CA backend ABI version";
        return false;
    }
    if (!api->backend_id || !*api->backend_id) {
        error = "backend_id is empty";
        return false;
    }
    if (!api->create || !api->destroy || !api->open_reader || !api->close_reader ||
        !api->start_service || !api->stop_service || !api->process_ts) {
        error = "required CA backend function is missing";
        return false;
    }
    return true;
}

} // namespace

CaBackendManager& CaBackendManager::instance() {
    static CaBackendManager manager;
    return manager;
}

CaBackendManager::CaBackendManager() {
    hostApi_.abi_version = DVBSTREAMER5_CA_BACKEND_ABI_V1;
    hostApi_.log = &CaBackendManager::hostLog;
    hostApi_.monotonic_ms = &CaBackendManager::hostMonotonicMs;

    LoadedBackend passthrough;
    passthrough.id = "passthrough";
    passthrough.displayName = "Passthrough (без декодирования)";
    passthrough.vendor = "DVBStreamer5";
    passthrough.path = "builtin";
    passthrough.builtin = true;
    passthrough.usable = true;
    backends_.emplace(passthrough.id, std::move(passthrough));

    // Discover external CA backends immediately so Newcamd is visible before client refresh.
    loadPluginsLocked();
}

CaBackendManager::~CaBackendManager() {
    stopAll();
    std::lock_guard<std::mutex> lock(mutex_);
    unloadPluginsLocked();
    for (auto& [id, backend] : backends_) {
        (void)id;
        if (backend.instance && backend.api && backend.api->destroy) {
            backend.api->destroy(backend.instance);
            backend.instance = nullptr;
        }
    }
}

void CaBackendManager::hostLog(int level, const char* backendId, const char* message) {
    const char* levelText = "INFO";
    if (level == DVBSTREAMER5_CA_LOG_DEBUG) levelText = "DEBUG";
    else if (level == DVBSTREAMER5_CA_LOG_WARN) levelText = "WARN";
    else if (level == DVBSTREAMER5_CA_LOG_ERROR) levelText = "ERROR";
    std::cerr << "CA backend[" << safeString(backendId) << "] " << levelText
              << ": " << safeString(message) << std::endl;
}

uint64_t CaBackendManager::hostMonotonicMs() {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}

std::string CaBackendManager::safeString(const char* value) {
    return value ? std::string(value) : std::string();
}

std::string CaBackendManager::extractDvbPids(const std::string& uri) {
    const auto query = uri.find('?');
    if (query == std::string::npos) return {};
    const std::string needle = "pids=";
    size_t start = uri.find(needle, query + 1);
    if (start == std::string::npos) return {};
    start += needle.size();
    size_t end = uri.find('&', start);
    std::string value = uri.substr(start, end == std::string::npos ? std::string::npos : end - start);
    // The application serializes ':' as %3A in DVB URIs.
    for (size_t pos = 0; (pos = value.find("%3A", pos)) != std::string::npos;) {
        value.replace(pos, 3, ":");
        ++pos;
    }
    for (size_t pos = 0; (pos = value.find("%3a", pos)) != std::string::npos;) {
        value.replace(pos, 3, ":");
        ++pos;
    }
    return value;
}

void CaBackendManager::configure(const std::vector<CamClientConfig>& clients) {
    std::lock_guard<std::mutex> lock(mutex_);
    clientPolicies_ = clients;
    if (!sessions_.empty()) {
        // Running streams keep their current plugin instances. Discovery is
        // refreshed when no CA sessions are active to avoid invalidating ABI
        // pointers while a transport probe is executing.
        return;
    }
    unloadPluginsLocked();
    loadPluginsLocked();
}

void CaBackendManager::unloadPluginsLocked() {
    for (auto it = backends_.begin(); it != backends_.end();) {
        LoadedBackend& backend = it->second;
        if (backend.builtin) {
            ++it;
            continue;
        }
        if (backend.instance && backend.api && backend.api->destroy) {
            backend.api->destroy(backend.instance);
            backend.instance = nullptr;
        }
        if (backend.library) {
            dlclose(backend.library);
            backend.library = nullptr;
        }
        it = backends_.erase(it);
    }
}

void CaBackendManager::loadPluginsLocked() {
    std::vector<std::filesystem::path> directories;
    const char* pluginDirectory = std::getenv("DVBSTREAMER5_CA_PLUGIN_DIR");
    if (pluginDirectory && *pluginDirectory) directories.emplace_back(pluginDirectory);

    std::error_code ec;
    const auto executable = std::filesystem::read_symlink("/proc/self/exe", ec);
    if (!ec && !executable.empty()) {
        const auto executableDir = executable.parent_path();
        directories.push_back(executableDir / "ca-plugins");
        directories.push_back(executableDir);
    }
    // Named DVBStreamer5 instances must not load plugins from the legacy
    // installation. With a private plugin path, scanning /opt/DVBStreamer5
    // also creates misleading duplicate-plugin messages.
    const char* instanceId = std::getenv("DVBSTREAMER5_INSTANCE_ID");
    if (!instanceId || !*instanceId) {
        directories.emplace_back(kDefaultPluginDirectory);
    }

    std::vector<std::string> files;
    std::set<std::string> seenDirectories;
    for (const auto& directory : directories) {
        const auto normalized = directory.lexically_normal().string();
        if (normalized.empty() || !seenDirectories.insert(normalized).second) continue;
        if (!std::filesystem::exists(directory, ec) || ec) {
            ec.clear();
            continue;
        }
        for (const auto& entry : std::filesystem::directory_iterator(directory, ec)) {
            if (ec) break;
            if (!entry.is_regular_file()) continue;
            const auto path = entry.path();
            if (path.extension() == ".so") files.push_back(path.string());
        }
        ec.clear();
    }

    std::sort(files.begin(), files.end());
    files.erase(std::unique(files.begin(), files.end()), files.end());
    std::set<std::string> loadedPluginFilenames;
    for (const auto& path : files) {
        const std::string filename = lowerAscii(std::filesystem::path(path).filename().string());
        if (!filename.empty() && loadedPluginFilenames.count(filename)) {
            std::cerr << "CA backend plugin duplicate filename ignored: " << path << std::endl;
            continue;
        }
        if (loadPluginFileLocked(path) && !filename.empty()) loadedPluginFilenames.insert(filename);
    }
    publishBackendInventoryLocked();
}

bool CaBackendManager::registerBuiltinBackendLocked(
    const dvbstreamer5_ca_backend_api_v1* api, const std::string& path) {
    std::string error;
    if (!validPluginApi(api, error)) {
        std::cerr << "Built-in CA backend rejected: " << path
                  << ": " << error << std::endl;
        return false;
    }
    const std::string id = safeString(api->backend_id);
    if (backends_.count(id)) {
        std::cerr << "Built-in CA backend duplicate id ignored: " << id << std::endl;
        return false;
    }
    void* instance = api->create(&hostApi_);
    if (!instance) {
        std::cerr << "Built-in CA backend create failed: " << id << std::endl;
        return false;
    }

    LoadedBackend backend;
    backend.id = id;
    backend.displayName = safeString(api->display_name);
    if (backend.displayName.empty()) backend.displayName = id;
    backend.vendor = safeString(api->vendor);
    backend.path = path;
    backend.capabilities = api->capabilities;
    backend.builtin = true;
    backend.usable = true;
    backend.api = api;
    backend.instance = instance;
    backends_.emplace(id, std::move(backend));
    std::cerr << "Built-in CA backend registered: id=" << id
              << " capabilities=0x" << std::hex << api->capabilities
              << std::dec << std::endl;
    return true;
}

bool CaBackendManager::loadPluginFileLocked(const std::string& path) {
    void* library = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (!library) {
        std::cerr << "CA backend plugin load failed: " << path << ": " << dlerror() << std::endl;
        return false;
    }

    dlerror();
    auto entry = reinterpret_cast<dvbstreamer5_ca_backend_get_api_v1_fn>(dlsym(library, DVBSTREAMER5_CA_BACKEND_ENTRY_V1));
    const char* symbolError = dlerror();
    if (symbolError || !entry) {
        std::cerr << "CA backend plugin missing entry point: " << path << std::endl;
        dlclose(library);
        return false;
    }

    const dvbstreamer5_ca_backend_api_v1* api = entry();
    std::string error;
    if (!validPluginApi(api, error)) {
        std::cerr << "CA backend plugin rejected: " << path << ": " << error << std::endl;
        dlclose(library);
        return false;
    }
    const std::string id = safeString(api->backend_id);
    if (backends_.count(id)) {
        std::cerr << "CA backend plugin duplicate id ignored: " << id << " path=" << path << std::endl;
        dlclose(library);
        return false;
    }

    void* instance = api->create(&hostApi_);
    if (!instance) {
        std::cerr << "CA backend plugin create failed: " << id << " path=" << path << std::endl;
        dlclose(library);
        return false;
    }

    LoadedBackend backend;
    backend.id = id;
    backend.displayName = safeString(api->display_name);
    if (backend.displayName.empty()) backend.displayName = id;
    backend.vendor = safeString(api->vendor);
    backend.path = path;
    backend.capabilities = api->capabilities;
    backend.usable = true;
    backend.library = library;
    backend.api = api;
    backend.instance = instance;
    backends_.emplace(id, std::move(backend));

    std::cerr << "CA backend plugin loaded: id=" << id
              << " path=" << path
              << " capabilities=0x" << std::hex << api->capabilities << std::dec << std::endl;
    return true;
}

CaBackendManager::LoadedBackend* CaBackendManager::findBackendLocked(const std::string& id) {
    auto found = backends_.find(id.empty() ? "passthrough" : id);
    return found == backends_.end() ? nullptr : &found->second;
}

const CaBackendManager::LoadedBackend* CaBackendManager::findBackendLocked(const std::string& id) const {
    auto found = backends_.find(id.empty() ? "passthrough" : id);
    return found == backends_.end() ? nullptr : &found->second;
}

bool CaBackendManager::ensureReaderOpenLocked(LoadedBackend& backend,
                                               const CaBackendReaderBinding& reader,
                                               std::string& error) {
    if (backend.id == "passthrough") {
        ++backend.readerRefs[reader.key];
        return true;
    }
    auto refs = backend.readerRefs.find(reader.key);
    if (refs != backend.readerRefs.end()) {
        ++refs->second;
        return true;
    }

    dvbstreamer5_ca_reader_info_v1 info{};
    info.reader_key = reader.key.c_str();
    info.device = reader.device.c_str();
    info.serial = reader.serial.c_str();
    info.display_name = reader.displayName.c_str();
    info.card_system = reader.cardSystem.c_str();
    info.caid = reader.caid.c_str();
    info.provider = reader.provider.c_str();
    info.backend_config_json = reader.backendConfig.c_str();
    info.max_services = reader.maxServices;

    char errorBuffer[512]{};
    const int result = backend.api->open_reader(backend.instance, &info, errorBuffer, sizeof(errorBuffer));
    if (result != DVBSTREAMER5_CA_RESULT_OK && result != DVBSTREAMER5_CA_RESULT_PASSTHROUGH) {
        error = errorBuffer[0] ? errorBuffer : "CA backend failed to open reader";
        return false;
    }
    backend.readerRefs[reader.key] = 1;
    return true;
}

void CaBackendManager::releaseReaderLocked(LoadedBackend& backend, const std::string& readerKey) {
    auto found = backend.readerRefs.find(readerKey);
    if (found == backend.readerRefs.end()) return;
    if (found->second > 1) {
        --found->second;
        return;
    }
    const ReaderIdentity identity{backend.id, readerKey};
    backend.readerRefs.erase(found);
    if (backend.id == "passthrough") return;
    if (stoppingReaders_.count(identity)) {
        // The previous teardown still holds a plugin call. Its last finisher
        // will close the reader, and new opens must wait for that close.
        closingReaders_.insert(identity);
    } else if (backend.api && backend.api->close_reader) {
        backend.api->close_reader(backend.instance, readerKey.c_str());
    }
}

bool CaBackendManager::startService(const StreamConfig& stream,
                                    const CaBackendReaderBinding& reader,
                                    std::string* error) {
    if (error) error->clear();
    const std::string backendId = reader.backendId.empty() ? "passthrough" : reader.backendId;
    const ReaderIdentity identity{backendId, reader.key};
    std::unique_lock<std::mutex> lock(mutex_);
    // Prevent an old close_reader from deleting newly started channels.
    readerClosedCv_.wait(lock, [&] { return closingReaders_.count(identity) == 0; });
    if (auto existing = sessions_.find(stream.id); existing != sessions_.end()) {
        if (existing->second.stopping) {
            if (error) *error = "CA backend session is still stopping: " + stream.id;
            return false;
        }
        return true;
    }
    LoadedBackend* backend = findBackendLocked(backendId);
    if (!backend || !backend->usable) {
        if (error) *error = "CA backend is not loaded: " + backendId;
        return false;
    }

    std::string openError;
    if (!ensureReaderOpenLocked(*backend, reader, openError)) {
        if (error) *error = openError;
        return false;
    }

    ServiceSession session;
    session.streamId = stream.id;
    session.streamName = stream.name;
    session.readerKey = reader.key;
    session.backendId = backend->id;
    const bool passthroughBackend = backend->id == "passthrough";
    session.passthrough = passthroughBackend || !(backend->capabilities & DVBSTREAMER5_CA_CAP_TS_INPLACE);
    session.status = session.passthrough ? "PASSTHROUGH_NO_DECODE" : "BACKEND_RESERVED";

    if (!passthroughBackend) {
        const std::string pids = extractDvbPids(stream.inputUri);
        dvbstreamer5_ca_service_info_v1 info{};
        info.stream_id = stream.id.c_str();
        info.stream_name = stream.name.c_str();
        info.service_id = stream.inputServiceId ? stream.inputServiceId : stream.serviceId;
        info.service_name = stream.serviceName.c_str();
        info.service_provider = stream.serviceProvider.c_str();
        info.input_uri = stream.inputUri.c_str();
        info.service_pids = pids.c_str();

        char errorBuffer[512]{};
        const int result = backend->api->start_service(
            backend->instance, reader.key.c_str(), &info, errorBuffer, sizeof(errorBuffer));
        if (result != DVBSTREAMER5_CA_RESULT_OK && result != DVBSTREAMER5_CA_RESULT_PASSTHROUGH) {
            releaseReaderLocked(*backend, reader.key);
            if (error) *error = errorBuffer[0] ? errorBuffer : "CA backend failed to start service";
            return false;
        }
        session.passthrough = result == DVBSTREAMER5_CA_RESULT_PASSTHROUGH ||
                              !(backend->capabilities & DVBSTREAMER5_CA_CAP_TS_INPLACE);
        session.status = session.passthrough ? "PASSTHROUGH_NO_DECODE" : "BACKEND_RESERVED";
    }

    sessions_.emplace(stream.id, std::move(session));
    std::cerr << "CA backend service reserved: stream=" << stream.id
              << " client=" << reader.key
              << " backend=" << backend->id
              << " mode=" << (passthroughBackend ? "passthrough" :
                              (backend->builtin ? "builtin" : "plugin")) << std::endl;
    return true;
}

void CaBackendManager::markServiceActive(const std::string& streamId) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto found = sessions_.find(streamId);
    if (found == sessions_.end() || found->second.stopping) return;
    found->second.active = true;
    if (found->second.status == "BACKEND_RESERVED") found->second.status = "BACKEND_ACTIVE";
}

void CaBackendManager::stopService(const std::string& streamId) {
    ServiceSession session;
    const dvbstreamer5_ca_backend_api_v1* api = nullptr;
    void* instance = nullptr;
    bool passthroughBackend = true;
    ReaderIdentity identity;

    {
        std::unique_lock<std::mutex> lock(mutex_);
        auto found = sessions_.find(streamId);
        if (found == sessions_.end()) return;
        if (found->second.stopping) return;

        // Keep the session registered while plugin teardown is in progress.
        // This prevents configure() from unloading the shared object while a
        // stop_service()/close_reader() call is executing outside mutex_.
        found->second.stopping = true;
        found->second.active = false;
        found->second.status = "STOPPING";
        auto gate = found->second.gate;
        gate->closing = true;
        gate->changed.notify_all();
        // Do not decrement reader refs or call stop_service until the active
        // TS call finishes. Waiting releases the global manager mutex.
        gate->changed.wait(lock, [&] { return !gate->busy; });
        session = found->second;

        LoadedBackend* backend = findBackendLocked(session.backendId);
        if (!backend) {
            sessions_.erase(found);
            return;
        }
        passthroughBackend = backend->id == "passthrough";
        api = backend->api;
        instance = backend->instance;
        identity = {backend->id, session.readerKey};

        // Wait for all in-progress stop_service callbacks before closing
        // the last reader. Keep other readers independent.
        if (!passthroughBackend) ++stoppingReaders_[identity];
        auto readerRef = backend->readerRefs.find(session.readerKey);
        if (readerRef != backend->readerRefs.end()) {
            if (readerRef->second > 1) {
                --readerRef->second;
            } else {
                backend->readerRefs.erase(readerRef);
                if (!passthroughBackend) closingReaders_.insert(identity);
            }
        }
    }

    // External plugin code is deliberately called with mutex_ released.  A
    // broken or slow backend may delay this stop thread, but /api/state and
    // other manager snapshots remain responsive and report STOPPING.
    if (!passthroughBackend && api && api->stop_service) {
        api->stop_service(instance, streamId.c_str());
    }

    bool closeReader = false;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!passthroughBackend) {
            auto stop = stoppingReaders_.find(identity);
            if (stop != stoppingReaders_.end() && --stop->second == 0)
                stoppingReaders_.erase(stop);
            closeReader = closingReaders_.count(identity) &&
                          stoppingReaders_.count(identity) == 0;
        }
    }
    // New starts wait for the last close to finish, not for other readers.
    if (closeReader && api && api->close_reader) {
        api->close_reader(instance, session.readerKey.c_str());
    }

    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (closeReader) closingReaders_.erase(identity);
        auto found = sessions_.find(streamId);
        if (found != sessions_.end() && found->second.stopping) {
            sessions_.erase(found);
        }
    }
    readerClosedCv_.notify_all();

    std::cerr << "CA backend service stopped: stream=" << streamId
              << " client=" << session.readerKey
              << " backend=" << session.backendId << std::endl;
}

void CaBackendManager::stopAll() {
    std::vector<std::string> streamIds;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        streamIds.reserve(sessions_.size());
        for (const auto& [id, session] : sessions_) {
            (void)session;
            streamIds.push_back(id);
        }
    }
    for (const auto& id : streamIds) {
        stopService(id);
    }
}

bool CaBackendManager::processTransport(const std::string& streamId, uint8_t* data, size_t size) {
    if (!data || size == 0) return true;
    using Clock = std::chrono::steady_clock;
    const auto entered = Clock::now();
    std::unique_lock<std::mutex> lock(mutex_);
    auto sessionIt = sessions_.find(streamId);
    if (sessionIt == sessions_.end()) return true;
    auto gate = sessionIt->second.gate;
    if (gate->closing) return true;
    gate->changed.wait(lock, [&] { return !gate->busy || gate->closing; });
    // A stop/restart may have removed this generation while we waited.
    if (gate->closing) return true;
    ServiceSession& session = sessionIt->second;
    if (session.stopping) return true;
    ++session.calls;
    session.bytes += size;
    if ((size % 188u) != 0u) {
        ++session.errors;
        session.status = "TS_ALIGNMENT_ERROR";
        session.lastError = "CA backend received a non-188-byte-aligned transport buffer";
        return false;
    }

    LoadedBackend* backend = findBackendLocked(session.backendId);
    if (!backend || backend->id == "passthrough" || !backend->api || !backend->api->process_ts) {
        session.status = "PASSTHROUGH_NO_DECODE";
        return true;
    }

    dvbstreamer5_ca_ts_result_v1 result{};
    const auto* api = backend->api;
    void* const instance = backend->instance;
    const bool parallel = (backend->capabilities & DVBSTREAMER5_CA_CAP_PARALLEL_TS) != 0;
    gate->busy = true;
    const auto started = Clock::now();
    if (parallel) lock.unlock();
    int rc = DVBSTREAMER5_CA_RESULT_ERROR;
    try {
        rc = api->process_ts(instance, streamId.c_str(), data, size, &result);
    } catch (...) {
        // The C ABI must not throw; still release the transport gate on error.
    }
    const auto finished = Clock::now();
    // The busy gate serializes the probe and pins the session until return.
    if (parallel) {
        try {
            gate->diagnostic.configure(streamId,"ca_manager");
            gate->diagnostic.ca(
                static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(started-entered).count()),
                static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::microseconds>(finished-started).count()),
                rc == DVBSTREAMER5_CA_RESULT_ERROR, rc == DVBSTREAMER5_CA_RESULT_RETRY);
        } catch (...) {}
        lock.lock();
    }
    // The registered session pins the backend until stop drains this gate.
    gate->busy = false;
    gate->changed.notify_all();
    const auto waitUs = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(started - entered).count());
    const auto runUs = static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(finished - started).count());
    session.transportWaitMaxUs = std::max(session.transportWaitMaxUs, waitUs);
    session.transportRunMaxUs = std::max(session.transportRunMaxUs, runUs);
    if (waitUs > 25000) ++session.transportSlowWaits;
    if (runUs > 25000) ++session.transportSlowCalls;
    session.packetsSeen += result.packets_seen;
    session.packetsChanged += result.packets_changed;
    session.packetsClear += result.packets_clear;
    session.packetsScrambled += result.packets_scrambled;
    // Keep STOPPING visible while the stop thread drains the active call.
    if (session.stopping) return rc != DVBSTREAMER5_CA_RESULT_ERROR;
    if (result.status[0]) session.status = result.status;

    if (rc == DVBSTREAMER5_CA_RESULT_OK) {
        if (!result.status[0]) session.status = "BACKEND_ACTIVE";
        return true;
    }
    if (rc == DVBSTREAMER5_CA_RESULT_PASSTHROUGH) {
        session.passthrough = true;
        if (!result.status[0]) session.status = "PASSTHROUGH_NO_DECODE";
        return true;
    }
    if (rc == DVBSTREAMER5_CA_RESULT_RETRY) {
        ++session.retries;
        if (!result.status[0]) session.status = "BACKEND_RETRY";
        return true; // preserve input TS while backend recovers
    }

    ++session.errors;
    session.lastError = result.status[0] ? result.status : "CA backend process_ts failed";
    session.status = "BACKEND_ERROR";
    // Fail open at the transport boundary: never destroy or truncate a valid TS
    // merely because an optional CA plugin failed. Decode telemetry will still
    // show scrambled packets to the UI.
    return false;
}

Json::Value CaBackendManager::backendToJsonLocked(const LoadedBackend& backend) const {
    Json::Value item;
    item["id"] = backend.id;
    item["display_name"] = backend.displayName;
    item["vendor"] = backend.vendor;
    item["path"] = backend.path;
    item["builtin"] = backend.builtin;
    item["usable"] = backend.usable;
    item["capabilities"] = Json::UInt(backend.capabilities);
    item["ts_inplace"] = (backend.capabilities & DVBSTREAMER5_CA_CAP_TS_INPLACE) != 0;
    item["multi_service"] = (backend.capabilities & DVBSTREAMER5_CA_CAP_MULTI_SERVICE) != 0;
    item["parallel_ts"] = (backend.capabilities & DVBSTREAMER5_CA_CAP_PARALLEL_TS) != 0;
    item["emm_managed"] = (backend.capabilities & DVBSTREAMER5_CA_CAP_EMM_MANAGED) != 0;
    item["entitlement_status"] = (backend.capabilities & DVBSTREAMER5_CA_CAP_ENTITLEMENT_STATUS) != 0;
    item["reader_reconnect"] = (backend.capabilities & DVBSTREAMER5_CA_CAP_READER_RECONNECT) != 0;
    item["load_error"] = backend.loadError;
    item["open_clients"] = Json::UInt(backend.readerRefs.size());
    // Do not call backend->status_json() from the HTTP snapshot path. Plugin
    // callbacks may wait on network/worker locks; dashboard state must remain
    // available even when a backend is unhealthy.
    item["plugin_status_deferred"] = backend.id != "passthrough" && backend.api && backend.api->status_json;
    item["backend_kind"] = backend.id == "passthrough" ? "passthrough" :
                           (backend.builtin ? "builtin" : "plugin");
    return item;
}

void CaBackendManager::publishBackendInventoryLocked() {
    Json::Value inventory(Json::arrayValue);
    for (const auto& entry : backends_) {
        auto item = backendToJsonLocked(entry.second);
        // Inventory is discovery metadata, not live session counters.
        item.removeMember("open_clients");
        inventory.append(std::move(item));
    }
    std::lock_guard<std::mutex> guard(inventoryMutex_);
    backendInventory_ = std::move(inventory);
}

Json::Value CaBackendManager::streamState(const std::string& streamId) const {
    Json::Value result;
    std::unique_lock<std::mutex> lock(mutex_, std::try_to_lock);
    if (!lock.owns_lock()) {
        result["managed"] = true;
        result["busy"] = true;
        result["status"] = "BACKEND_BUSY";
        return result;
    }
    auto found = sessions_.find(streamId);
    if (found == sessions_.end()) {
        result["managed"] = false;
        result["backend_id"] = "";
        result["status"] = "NO_BACKEND_SESSION";
        return result;
    }
    const ServiceSession& session = found->second;
    result["managed"] = true;
    result["backend_id"] = session.backendId;
    result["client"] = session.readerKey;
    result["active"] = session.active;
    result["stopping"] = session.stopping;
    result["passthrough"] = session.passthrough;
    result["status"] = session.status;
    result["calls"] = Json::UInt64(session.calls);
    result["transport_wait_max_us"] = Json::UInt64(session.transportWaitMaxUs);
    result["transport_run_max_us"] = Json::UInt64(session.transportRunMaxUs);
    result["transport_slow_waits"] = Json::UInt64(session.transportSlowWaits);
    result["transport_slow_calls"] = Json::UInt64(session.transportSlowCalls);
    result["bytes"] = Json::UInt64(session.bytes);
    result["errors"] = Json::UInt64(session.errors);
    result["retries"] = Json::UInt64(session.retries);
    result["packets_seen"] = Json::UInt64(session.packetsSeen);
    result["packets_changed"] = Json::UInt64(session.packetsChanged);
    result["packets_clear"] = Json::UInt64(session.packetsClear);
    result["packets_scrambled"] = Json::UInt64(session.packetsScrambled);
    result["last_error"] = session.lastError;
    const LoadedBackend* backend = findBackendLocked(session.backendId);
    result["native_plugin"] = backend && backend->id != "passthrough" &&
                              (backend->capabilities & DVBSTREAMER5_CA_CAP_TS_INPLACE) != 0 &&
                              !session.passthrough;
    result["builtin"] = backend && backend->builtin;
    if (backend) {
        result["display_name"] = backend->displayName;
        result["capabilities"] = Json::UInt(backend->capabilities);
    }
    return result;
}

Json::Value CaBackendManager::snapshot() const {
    Json::Value root;
    std::string directory = kDefaultPluginDirectory;
    const char* pluginDirectory = std::getenv("DVBSTREAMER5_CA_PLUGIN_DIR");
    if (pluginDirectory && *pluginDirectory) directory = pluginDirectory;
    std::unique_lock<std::mutex> lock(mutex_, std::try_to_lock);
    if (!lock.owns_lock()) {
        root["abi_version"] = Json::UInt(DVBSTREAMER5_CA_BACKEND_ABI_V1);
        root["plugin_directory"] = directory;
        root["network_ca_server"] = false;
        root["external_key_export"] = false;
        root["raw_control_word_api"] = false;
        root["busy"] = true;
        root["status"] = "BACKEND_BUSY";

        // Discovery is published independently of the transport/session lock.
        // Never fabricate a loaded plugin or replace a real inventory with an
        // empty list merely because a plugin callback is busy.
        {
            std::lock_guard<std::mutex> guard(inventoryMutex_);
            root["backends"] = backendInventory_;
        }
        root["backends_cached"] = true;
        return root;
    }
    root["abi_version"] = Json::UInt(DVBSTREAMER5_CA_BACKEND_ABI_V1);
    root["plugin_directory"] = directory;
    root["network_ca_server"] = false;
    root["external_key_export"] = false;
    root["raw_control_word_api"] = false;
    root["sessions"] = Json::UInt(sessions_.size());

    Json::Value backends(Json::arrayValue);
    for (const auto& [id, backend] : backends_) {
        (void)id;
        backends.append(backendToJsonLocked(backend));
    }
    root["backends"] = backends;
    return root;
}
