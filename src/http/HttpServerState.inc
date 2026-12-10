namespace {
// Resolve physical DVB hardware without opening or retuning a frontend.
// Several /dev/dvb/adapterN frontends can belong to one multi-tuner PCIe card.
std::string physicalDvbCardKey(int adapter, int frontend) {
    const std::filesystem::path device =
        std::filesystem::path("/sys/class/dvb") /
        ("dvb" + std::to_string(adapter) + ".frontend" + std::to_string(frontend)) /
        "device";
    std::error_code ec;
    auto resolved = std::filesystem::canonical(device, ec);
    if (!ec) {
        static const std::regex pci(R"(^[0-9a-fA-F]{4}:[0-9a-fA-F]{2}:[0-9a-fA-F]{2}\.[0-7]$)");
        static const std::regex usb(R"(^[0-9]+-[0-9]+(\.[0-9]+)*$)");
        // Nearest physical controller wins: USB cards must not accidentally
        // collapse into their common upstream PCI USB controller.
        while (!resolved.empty() && resolved != resolved.root_path()) {
            const std::string name = resolved.filename().string();
            if (std::regex_match(name, usb)) return "usb:" + name;
            if (std::regex_match(name, pci)) return "pci:" + name;
            const auto parent = resolved.parent_path();
            if (parent == resolved) break;
            resolved = parent;
        }
    }
    // Virtual/unsupported devices are still grouped deterministically.
    return "adapter:" + std::to_string(adapter);
}
} // namespace

std::string HttpServer::listInterfaces() {
    Json::Value root;
    // V513: loopback is selectable for locally served stream outputs.
    auto interfaces = enumerateNetworkInterfaces(true);
    for (auto& iface : interfaces) {
        Json::Value item;
        item["name"] = iface.name;
        item["address"] = iface.address;
        root.append(item);
    }
    Json::StreamWriterBuilder writer;
    return Json::writeString(writer, root);
}

namespace {

// Read-only GPU discovery. Avoid shell commands (including nvidia-smi) and
// heavyweight media initialization in the 3-second metrics polling path.
// Each /proc/stat cpuN represents a logical CPU (hardware thread).
// Use each caller's own previous counters to avoid mutual sampling interference.
Json::Value collectLogicalCpuCores(
    std::map<unsigned int, std::pair<std::uint64_t, std::uint64_t>>& previous) {
    Json::Value rows(Json::arrayValue);
    std::ifstream proc("/proc/stat");
    std::string line;
    std::set<unsigned int> seen;
    while (std::getline(proc,line) && rows.size() < 256U) {
        std::istringstream input(line);
        std::string label;
        if (!(input >> label) || label.size() < 4U ||
            label.compare(0,3,"cpu") != 0 ||
            !std::all_of(label.begin()+3,label.end(),
                         [](unsigned char c){ return c >= '0' && c <= '9'; }))
            continue;
        unsigned long id = 0;
        try { id = std::stoul(label.substr(3)); } catch (...) { continue; }
        if (id > 4095U) continue;
        std::uint64_t user=0,nice=0,sys=0,idle=0,wait=0,irq=0,soft=0,steal=0;
        if (!(input >> user >> nice >> sys >> idle >> wait >> irq >> soft >> steal))
            continue;
        const std::uint64_t total=user+nice+sys+idle+wait+irq+soft+steal;
        const std::uint64_t idleTicks=idle+wait;
        const auto found=previous.find(static_cast<unsigned int>(id));
        Json::Value row(Json::objectValue);
        row["id"]=static_cast<unsigned int>(id);
        if (found != previous.end() && total > found->second.first &&
            idleTicks >= found->second.second) {
            const std::uint64_t delta=total-found->second.first;
            const std::uint64_t idleDelta=idleTicks-found->second.second;
            row["percent"]=std::clamp(100.0*static_cast<double>(
                delta-std::min(delta,idleDelta))/delta,0.0,100.0);
        }
        previous[static_cast<unsigned int>(id)]={total,idleTicks};
        seen.insert(static_cast<unsigned int>(id));
        rows.append(std::move(row));
    }
    for(auto it=previous.begin();it!=previous.end();) {
        if(!seen.count(it->first)) it=previous.erase(it);
        else ++it;
    }
    return rows;
}

// The process utime+stime count is in the same kernel tick units as /proc/stat.
bool readDvbStreamerCpuTicks(std::uint64_t& ticks) {
    std::ifstream stat("/proc/self/stat");
    std::string line;
    if (!std::getline(stat,line)) return false;
    const auto right = line.rfind(')');
    if (right == std::string::npos || right+2U >= line.size()) return false;
    // Tokens after the executable name start with field 3 (state).
    std::istringstream fields(line.substr(right+2U));
    std::string token;
    std::uint64_t user = 0, kernel = 0;
    for (int field=3; field<=15; ++field) {
        if (!(fields >> token)) return false;
        if (field==14 || field==15) {
            try {
                const auto n=std::stoull(token);
                if (field==14) user=n;
                else kernel=n;
            } catch (...) { return false; }
        }
    }
    ticks=user+kernel;
    return true;
}

std::uint64_t dvbStreamerResidentKb() {
    std::ifstream status("/proc/self/status");
    std::string line;
    while (std::getline(status,line)) {
        if (line.rfind("VmRSS:",0)==0) {
            std::istringstream value(line.substr(6));
            std::uint64_t kb=0;
            if (value >> kb) return kb;
        }
    }
    return 0;
}

// Linux DRM fdinfo exposes process-owned GPU engine busy time and GPU memory.
// This is per-process accounting, not the whole-card GPU utilization.
// Only DRM drivers exporting fdinfo counters can provide these measurements.
// Values are cumulative nanoseconds and must be differentiated between polls.
struct ProcessGpuFdinfo {
    // i915: drm-engine-<name>: <ns> ns
    std::map<std::string, std::uint64_t> engineNanoseconds;
    // Intel xe: drm-cycles-<name> and drm-total-cycles-<name>.
    std::map<std::string, std::uint64_t> engineBusyCycles;
    std::map<std::string, std::uint64_t> engineTotalCycles;
    std::map<std::string, std::uint64_t> memoryBytes;
};
ProcessGpuFdinfo collectDvbStreamerDrmFdinfo() {
    ProcessGpuFdinfo result;
    const std::filesystem::path dir("/proc/self/fdinfo");
    std::error_code ec;
    std::filesystem::directory_iterator it(dir,ec),end;
    std::set<std::string> uniqueClients;
    std::size_t scanned=0;
    for (;!ec && it!=end && scanned<512U;it.increment(ec),++scanned) {
        std::ifstream file(it->path());
        if (!file) continue;
        std::string line, device, clientId;
        std::map<std::string,std::uint64_t> engines;
        std::map<std::string,std::uint64_t> busyCycles;
        std::map<std::string,std::uint64_t> totalCycles;
        std::uint64_t totalMemory=0;
        while (std::getline(file,line)) {
            if (line.size()>512U) continue;
            const auto colon=line.find(':');
            if (colon==std::string::npos) continue;
            const std::string key=line.substr(0,colon);
            std::istringstream value(line.substr(colon+1U));
            if (key=="drm-pdev") value >> device;
            else if (key=="drm-client-id") value >> clientId;
            else if (key.compare(0,11,"drm-engine-")==0) {
                std::uint64_t ns=0;
                std::string unit;
                if (value>>ns>>unit && unit=="ns" && engines.size()<32U)
                    engines[key.substr(11)]=ns;
            } else if (key.compare(0,17,"drm-total-cycles-")==0) {
                std::uint64_t cycles=0;
                if (value >> cycles && totalCycles.size()<32U)
                    totalCycles[key.substr(17)]=cycles;
            } else if (key.compare(0,11,"drm-cycles-")==0) {
                std::uint64_t cycles=0;
                if (value >> cycles && busyCycles.size()<32U)
                    busyCycles[key.substr(11)]=cycles;
            } else if (key=="drm-memory-vram" || key=="drm-memory-system") {
                std::uint64_t count=0;
                std::string unit;
                if (value>>count>>unit && unit=="KiB")
                    totalMemory+=count*1024ULL;
            }
        }
        if (device.empty()) continue;
        // Multiple duplicated FDs often refer to the same DRM client.
        const std::string clientKey=device+":"+clientId;
        if (!clientId.empty() && !uniqueClients.insert(clientKey).second)
            continue;
        for (const auto& [engine,ns]:engines)
            result.engineNanoseconds[device+":"+engine]+=ns;
        // Use only matching Xe cycle pairs. A raw busy-cycle counter has no
        // meaningful percentage without a corresponding total-cycle clock.
        for (const auto& [engine,busy]:busyCycles) {
            const auto total=totalCycles.find(engine);
            if (total==totalCycles.end()) continue;
            result.engineBusyCycles[device+":"+engine]+=busy;
            result.engineTotalCycles[device+":"+engine]+=total->second;
        }
        result.memoryBytes[device]+=totalMemory;
    }
    return result;
}

Json::Value buildDvbStreamerDrmMetrics(
    const ProcessGpuFdinfo& sample,
    std::map<std::string,std::uint64_t>& previous,
    std::map<std::string,std::uint64_t>& previousBusyCycles,
    std::map<std::string,std::uint64_t>& previousTotalCycles,
    double elapsedSeconds) {
    Json::Value gpus(Json::arrayValue);
    std::map<std::string,Json::Value> grouped;
    for (const auto& [key,now]:sample.engineNanoseconds) {
        // A PCI BDF itself contains ':' (e.g. 0000:03:00.0).
        const auto separator=key.rfind(':');
        if (separator==std::string::npos) continue;
        const auto device=key.substr(0,separator);
        const auto engine=key.substr(separator+1U);
        const auto prior=previous.find(key);
        if (prior!=previous.end() && now>=prior->second && elapsedSeconds>0) {
            const double percent=std::clamp(
                (static_cast<double>(now-prior->second)/1e9/elapsedSeconds)*100.0,
                0.0,100.0);
            grouped[device]["engines"][engine]=percent;
        }
    }
    // Intel Xe reports busy/total GPU cycles rather than nanoseconds. Avoid
    // double-reporting engines that already have a valid nanosecond reading.
    for (const auto& [key,busyNow]:sample.engineBusyCycles) {
        if (sample.engineNanoseconds.count(key)) continue;
        const auto totalNow=sample.engineTotalCycles.find(key);
        const auto busyBefore=previousBusyCycles.find(key);
        const auto totalBefore=previousTotalCycles.find(key);
        if (totalNow==sample.engineTotalCycles.end() ||
            busyBefore==previousBusyCycles.end() ||
            totalBefore==previousTotalCycles.end() ||
            busyNow<busyBefore->second ||
            totalNow->second<=totalBefore->second) continue;
        const std::uint64_t deltaTotal=totalNow->second-totalBefore->second;
        const std::uint64_t deltaBusy=busyNow-busyBefore->second;
        const auto separator=key.rfind(':');
        if (separator==std::string::npos) continue;
        const auto device=key.substr(0,separator);
        const auto engine=key.substr(separator+1U);
        grouped[device]["engines"][engine]=std::clamp(
            100.0*static_cast<double>(deltaBusy)/static_cast<double>(deltaTotal),
            0.0,100.0);
    }
    previous=sample.engineNanoseconds;
    previousBusyCycles=sample.engineBusyCycles;
    previousTotalCycles=sample.engineTotalCycles;
    for (const auto& [device,bytes]:sample.memoryBytes)
        grouped[device]["memory_used_mb"]=static_cast<double>(bytes)/1048576.0;
    for (auto& [device,gpu]:grouped) {
        gpu["pci_bus_id"]=device;
        gpus.append(std::move(gpu));
    }
    return gpus;
}

bool gpuSysfsNumber(const std::filesystem::path& path, std::uint64_t& value) {
    std::ifstream file(path);
    return static_cast<bool>(file >> value);
}

struct GpuNvml {
    using Handle = void*;
    struct Utilization { unsigned int gpu = 0; unsigned int memory = 0; };
    struct Memory { unsigned long long total = 0; unsigned long long free = 0; unsigned long long used = 0; };
    using Init = int (*)();
    using Shutdown = int (*)();
    using Count = int (*)(unsigned int*);
    using DeviceByIndex = int (*)(unsigned int, Handle*);
    using DeviceName = int (*)(Handle, char*, unsigned int);
    using DeviceUtil = int (*)(Handle, Utilization*);
    using DeviceMemory = int (*)(Handle, Memory*);
    using DeviceEngine = int (*)(Handle, unsigned int*, unsigned int*);
    struct ProcessInfo {
        unsigned int pid = 0;
        unsigned long long usedGpuMemory = 0;
        unsigned int gpuInstanceId = 0;
        unsigned int computeInstanceId = 0;
    };
    using DeviceProcesses = int (*)(Handle, unsigned int*, ProcessInfo*);
    void* library = nullptr;
    Init init = nullptr;
    Shutdown shutdown = nullptr;
    Count count = nullptr;
    DeviceByIndex byIndex = nullptr;
    DeviceName name = nullptr;
    DeviceUtil utilization = nullptr;
    DeviceMemory memory = nullptr;
    DeviceEngine encoder = nullptr;
    DeviceEngine decoder = nullptr;
    DeviceProcesses computeProcesses = nullptr;
    DeviceProcesses graphicsProcesses = nullptr;
    bool available = false;

    GpuNvml() {
        library = dlopen("libnvidia-ml.so.1", RTLD_LAZY | RTLD_LOCAL);
        if (!library) return;
        init = reinterpret_cast<Init>(dlsym(library, "nvmlInit_v2"));
        shutdown = reinterpret_cast<Shutdown>(dlsym(library, "nvmlShutdown"));
        count = reinterpret_cast<Count>(dlsym(library, "nvmlDeviceGetCount_v2"));
        byIndex = reinterpret_cast<DeviceByIndex>(dlsym(library, "nvmlDeviceGetHandleByIndex_v2"));
        name = reinterpret_cast<DeviceName>(dlsym(library, "nvmlDeviceGetName"));
        utilization = reinterpret_cast<DeviceUtil>(dlsym(library, "nvmlDeviceGetUtilizationRates"));
        memory = reinterpret_cast<DeviceMemory>(dlsym(library, "nvmlDeviceGetMemoryInfo"));
        encoder = reinterpret_cast<DeviceEngine>(dlsym(library, "nvmlDeviceGetEncoderUtilization"));
        decoder = reinterpret_cast<DeviceEngine>(dlsym(library, "nvmlDeviceGetDecoderUtilization"));
        // Optional NVML process-memory accounting; unsupported drivers return N/A.
        computeProcesses = reinterpret_cast<DeviceProcesses>(
            dlsym(library, "nvmlDeviceGetComputeRunningProcesses_v2"));
        graphicsProcesses = reinterpret_cast<DeviceProcesses>(
            dlsym(library, "nvmlDeviceGetGraphicsRunningProcesses_v2"));
        available = init && shutdown && count && byIndex &&
            init() == 0;
    }
    ~GpuNvml() {
        if (available) shutdown();
        if (library) dlclose(library);
    }
    GpuNvml(const GpuNvml&) = delete;
    GpuNvml& operator=(const GpuNvml&) = delete;
};

Json::Value collectGpuMetrics() {
    Json::Value gpus(Json::arrayValue);
    // Static lifetime avoids repeated NVML init/shutdown and driver calls.
    static GpuNvml nvml;
    bool nvmlPresent = false;
    if (nvml.available) {
        unsigned int count = 0;
        if (nvml.count(&count) == 0) {
            for (unsigned int i = 0; i < count && i < 32U; ++i) {
                GpuNvml::Handle device = nullptr;
                if (nvml.byIndex(i, &device) != 0) continue;
                Json::Value gpu(Json::objectValue);
                gpu["vendor"] = "NVIDIA";
                gpu["source"] = "NVML";
                gpu["name"] = "NVIDIA GPU " + std::to_string(i);
                if (nvml.name) {
                    char label[128]{};
                    if (nvml.name(device, label, sizeof(label)) == 0)
                        gpu["name"] = label;
                }
                if (nvml.utilization) {
                    GpuNvml::Utilization util{};
                    if (nvml.utilization(device, &util) == 0) {
                        gpu["utilization_percent"] = std::min(100U, util.gpu);
                        gpu["memory_controller_percent"] = std::min(100U, util.memory);
                    }
                }
                Json::Value engines(Json::objectValue);
                // NVML reports per-encoder/decoder aggregate utilization,
                // not utilization of individual CUDA/shader cores.
                if (nvml.encoder) {
                    unsigned int percent=0, sampleUs=0;
                    if (nvml.encoder(device,&percent,&sampleUs)==0)
                        engines["encode"]=std::min(100U,percent);
                }
                if (nvml.decoder) {
                    unsigned int percent=0, sampleUs=0;
                    if (nvml.decoder(device,&percent,&sampleUs)==0)
                        engines["decode"]=std::min(100U,percent);
                }
                if (gpu.isMember("memory_controller_percent"))
                    engines["memory"]=gpu["memory_controller_percent"];
                if (!engines.empty()) gpu["engines"]=std::move(engines);
                // Report only memory explicitly attributed to this process.
                // NVML does not provide universal per-process GPU percentage.
                unsigned long long selfGpuBytes = 0;
                bool selfGpuSeen = false;
                const auto findProcess = [&](GpuNvml::DeviceProcesses fn) {
                    if (!fn) return;
                    std::vector<GpuNvml::ProcessInfo> processes(128U);
                    unsigned int length = static_cast<unsigned int>(processes.size());
                    if (fn(device,&length,processes.data()) != 0) return;
                    for (unsigned int pi=0;pi<std::min<unsigned int>(length,128U);++pi) {
                        const auto& item=processes[pi];
                        if (item.pid==static_cast<unsigned int>(::getpid()) &&
                            item.usedGpuMemory != ~0ULL) {
                            selfGpuBytes=std::max(selfGpuBytes,item.usedGpuMemory);
                            selfGpuSeen=true;
                        }
                    }
                };
                findProcess(nvml.computeProcesses);
                findProcess(nvml.graphicsProcesses);
                if (selfGpuSeen)
                    gpu["process_memory_used_mb"] =
                        static_cast<double>(selfGpuBytes) / 1048576.0;
                if (nvml.memory) {
                    GpuNvml::Memory mem{};
                    if (nvml.memory(device, &mem) == 0) {
                        gpu["memory_used_mb"] = static_cast<double>(mem.used) / (1024.0 * 1024.0);
                        gpu["memory_total_mb"] = static_cast<double>(mem.total) / (1024.0 * 1024.0);
                    }
                }
                nvmlPresent = true;
                gpus.append(std::move(gpu));
            }
        }
    }

    const std::filesystem::path drm("/sys/class/drm");
    std::error_code ec;
    std::filesystem::directory_iterator it(drm, ec), end;
    for (; !ec && it != end && gpus.size() < 64U; it.increment(ec)) {
        const std::string card = it->path().filename().string();
        if (card.rfind("card", 0) != 0 || card.size() <= 4U ||
            !std::all_of(card.begin() + 4, card.end(),
                [](unsigned char c) { return c >= '0' && c <= '9'; }))
            continue;
        const auto dev = it->path() / "device";
        std::ifstream vendorFile(dev / "vendor");
        std::string vendorHex;
        if (!(vendorFile >> vendorHex)) continue;
        std::string vendor = "GPU";
        if (vendorHex == "0x10de") vendor = "NVIDIA";
        else if (vendorHex == "0x1002") vendor = "AMD";
        else if (vendorHex == "0x8086") vendor = "Intel";
        else if (vendorHex == "0x13b5") vendor = "Arm";
        if (vendor == "NVIDIA" && nvmlPresent) continue;

        Json::Value gpu(Json::objectValue);
        gpu["name"] = vendor + " (" + card + ")";
        gpu["vendor"] = vendor;
        gpu["source"] = "DRM";
        gpu["card"] = card;
        {
            std::error_code pciError;
            const auto realDev = std::filesystem::canonical(dev,pciError);
            if (!pciError && realDev.filename().string().find(':') != std::string::npos)
                gpu["pci_bus_id"] = realDev.filename().string();
        }
        std::uint64_t value = 0;
        if (gpuSysfsNumber(dev / "gpu_busy_percent", value))
            gpu["utilization_percent"] = static_cast<unsigned int>(std::min<std::uint64_t>(value, 100));
        std::uint64_t used = 0, total = 0;
        if (gpuSysfsNumber(dev / "mem_info_vram_used", used) &&
            gpuSysfsNumber(dev / "mem_info_vram_total", total) && total > 0) {
            gpu["memory_used_mb"] = static_cast<double>(used) / (1024.0 * 1024.0);
            gpu["memory_total_mb"] = static_cast<double>(total) / (1024.0 * 1024.0);
        }
        gpus.append(std::move(gpu));
    }
    return gpus;
}

} // namespace

namespace {

constexpr const char* kSystemLoadHistoryPath = "/var/lib/dvbstreamer5/system-load-history.jsonl";
constexpr std::uintmax_t kSystemLoadHistoryCompactBytes = 2ULL * 1024ULL * 1024ULL;
constexpr int64_t kSystemLoadHistoryRetentionSeconds = 24LL * 60LL * 60LL;
std::mutex& systemLoadHistoryDiskMutex() {
    static std::mutex lock;
    return lock;
}
int64_t systemLoadUnixTime() {
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}
bool parseSystemLoadRow(const std::string& line, Json::Value& data) {
    if (line.empty() || line.size() > 16384U) return false;
    Json::CharReaderBuilder parser;
    std::string errors;
    std::istringstream input(line);
    return Json::parseFromStream(parser, input, &data, &errors) &&
        data.isObject() && data.isMember("t") && data["t"].isNumeric();
}
void compactSystemLoadHistory(int64_t now) {
    const std::filesystem::path file(kSystemLoadHistoryPath);
    const auto temp = file.string() + ".tmp";
    std::ifstream input(file, std::ios::binary);
    std::ofstream output(temp, std::ios::binary | std::ios::trunc);
    if (!input.is_open() || !output.is_open()) return;
    std::string line;
    const int64_t cutoff = now - kSystemLoadHistoryRetentionSeconds;
    const int64_t recentCutoff = now - 3600; // Keep the most recent hour at 30 s.
    std::error_code sizeError;
    const auto bytes = std::filesystem::file_size(file, sizeError);
    const int64_t olderStep = static_cast<int64_t>(
        std::max<std::uintmax_t>(2U,
          (sizeError ? 2U : bytes / kSystemLoadHistoryCompactBytes + 1U))) * 60LL;
    int64_t lastOlderSaved = 0;
    while (std::getline(input, line)) {
        Json::Value row;
        if (!parseSystemLoadRow(line, row)) continue;
        const int64_t time = row["t"].asInt64();
        if (time < cutoff) continue;
        if (time < recentCutoff) {
            if (lastOlderSaved > 0 && time - lastOlderSaved < olderStep)
                continue;
            lastOlderSaved = time;
        }
        output << line << '\n';
    }
    output.flush();
    if (!output.good()) {
        output.close();
        std::error_code error;
        std::filesystem::remove(temp, error);
        return;
    }
    output.close();
    input.close();
    std::error_code ec;
    std::filesystem::rename(temp, file, ec);
    if (ec) {
        std::cerr << "SYSTEM LOAD HISTORY compact failed: " << ec.message() << '\n';
        std::filesystem::remove(temp, ec);
    }
}

} // namespace

void HttpServer::resetSystemLoadHistoryOnStartup() {
    // User-selected policy: chart history is valid only for this run.
    // Keep the on-disk journal during uptime, clear it when DVBStreamer5 starts.
    std::lock_guard<std::mutex> guard(systemLoadHistoryDiskMutex());
    std::error_code error;
    std::filesystem::create_directories(
        std::filesystem::path(kSystemLoadHistoryPath).parent_path(), error);
    if (error) {
        std::cerr << "SYSTEM LOAD HISTORY reset mkdir failed: "
                  << error.message() << '\n';
        return;
    }
    std::ofstream fresh(kSystemLoadHistoryPath,
                        std::ios::binary | std::ios::trunc);
    if (!fresh.is_open())
        std::cerr << "SYSTEM LOAD HISTORY cannot clear at startup: "
                  << kSystemLoadHistoryPath << '\n';
}

void HttpServer::recordSystemLoadHistorySample() {
    // Independent 30-second server-side sampler, even if nobody has the UI open.
    // All work is best-effort and never influences the streaming pipeline.
    std::ifstream stat("/proc/stat");
    std::string tag;
    uint64_t user=0,nice=0,sys=0,idle=0,wait=0,irq=0,soft=0,steal=0;
    if (!(stat >> tag >> user >> nice >> sys >> idle >> wait >> irq >> soft >> steal)
        || tag != "cpu") return;
    const uint64_t total = user+nice+sys+idle+wait+irq+soft+steal;
    const uint64_t idleTotal = idle+wait;
    double cpuPercent = 0.0;
    if (previousHistoryCpuTotal_ > 0 && total > previousHistoryCpuTotal_ &&
        idleTotal >= previousHistoryCpuIdle_) {
        const uint64_t delta = total - previousHistoryCpuTotal_;
        const uint64_t idleDelta = idleTotal - previousHistoryCpuIdle_;
        cpuPercent = 100.0 * static_cast<double>(delta - std::min(delta,idleDelta))/delta;
    }
    std::uint64_t processTicks=0;
    const bool hasProcessCpu=readDvbStreamerCpuTicks(processTicks);
    const bool hasProcessDelta=hasProcessCpu && previousHistoryProcessTicks_>0 &&
        processTicks>=previousHistoryProcessTicks_ && previousHistoryCpuTotal_>0 &&
        total>previousHistoryCpuTotal_;
    const double appCpuPercent=hasProcessDelta
        ? std::clamp(100.0*static_cast<double>(processTicks-previousHistoryProcessTicks_)/
                     static_cast<double>(total-previousHistoryCpuTotal_),0.0,100.0)
        : 0.0;
    if (hasProcessCpu) previousHistoryProcessTicks_=processTicks;
    previousHistoryCpuTotal_ = total;
    previousHistoryCpuIdle_ = idleTotal;

    uint64_t totalKb = 0, availableKb = 0;
    std::ifstream mem("/proc/meminfo");
    std::string name, unit;
    uint64_t kb = 0;
    while (mem >> name >> kb >> unit) {
        if (name == "MemTotal:") totalKb = kb;
        else if (name == "MemAvailable:") availableKb = kb;
    }
    Json::Value row(Json::objectValue);
    const int64_t now = systemLoadUnixTime();
    row["t"] = Json::Int64(now);
    row["cpu"] = std::clamp(cpuPercent,0.0,100.0);
    if (hasProcessDelta) row["app_cpu"]=appCpuPercent;
    if (totalKb) row["app_ram"]=
        std::clamp(100.0*static_cast<double>(dvbStreamerResidentKb())/totalKb,0.0,100.0);
    row["app_ram_mb"]=static_cast<double>(dvbStreamerResidentKb())/1024.0;
    Json::Value cores(Json::arrayValue);
    const auto cpuCores = collectLogicalCpuCores(previousHistoryCoreTicks_);
    for (const auto& core : cpuCores) {
        if (!core.isMember("percent")) continue;
        Json::Value item(Json::arrayValue);
        item.append(core["id"]);
        item.append(core["percent"]);
        cores.append(std::move(item));
    }
    row["cores"] = std::move(cores);
    if (totalKb) row["ram"] =
        100.0 * static_cast<double>(totalKb-std::min(totalKb,availableKb))/totalKb;
    Json::Value cards(Json::arrayValue);
    const auto gpus = collectGpuMetrics();
    for (Json::ArrayIndex i=0; i < gpus.size() && i < 32U; ++i) {
        const auto& gpu = gpus[i];
        Json::Value item(Json::objectValue);
        // The key is shared with the browser live-series key.
        const std::string source = gpu.get("source","DRM").asString();
        const std::string name = gpu.get("name","GPU").asString();
        const std::string card = gpu.get("card","").asString();
        item["id"] = "gpu:" + source + ":" +
            (card.empty()?std::to_string(i)+":"+name:card);
        if (gpu.isMember("pci_bus_id")) item["pci_bus_id"]=gpu["pci_bus_id"];
        if (gpu.isMember("utilization_percent"))
            item["usage"] = gpu["utilization_percent"];
        if (gpu.isMember("process_memory_used_mb") &&
            gpu.get("memory_total_mb",0.0).asDouble()>0)
            item["app_vram"] = std::clamp(100.0*
                gpu["process_memory_used_mb"].asDouble()/
                gpu["memory_total_mb"].asDouble(),0.0,100.0);
        if (gpu.isMember("engines"))
            item["engines"] = gpu["engines"];
        const double memTotal = gpu.get("memory_total_mb",0.0).asDouble();
        if (memTotal > 0 && gpu.isMember("memory_used_mb"))
            item["vram"] = std::clamp(
                100.0*gpu["memory_used_mb"].asDouble()/memTotal,0.0,100.0);
        cards.append(std::move(item));
    }
    row["gpus"] = std::move(cards);
    const auto drm=collectDvbStreamerDrmFdinfo();
    const auto processGpu=buildDvbStreamerDrmMetrics(drm,
        previousHistoryDrmEngineNs_,
        previousHistoryDrmBusyCycles_,previousHistoryDrmTotalCycles_,30.0);
    row["app_gpus"]=processGpu;
    Json::StreamWriterBuilder writer;
    writer["indentation"] = "";

    std::lock_guard<std::mutex> guard(systemLoadHistoryDiskMutex());
    std::error_code ec;
    std::filesystem::create_directories(
        std::filesystem::path(kSystemLoadHistoryPath).parent_path(),ec);
    if (ec) {
        std::cerr << "SYSTEM LOAD HISTORY directory unavailable: " << ec.message() << '\n';
        return;
    }
    std::ofstream file(kSystemLoadHistoryPath, std::ios::app | std::ios::binary);
    if (!file) {
        std::cerr << "SYSTEM LOAD HISTORY cannot append: " << kSystemLoadHistoryPath << '\n';
        return;
    }
    file << Json::writeString(writer,row) << '\n';
    file.close();
    const auto size = std::filesystem::file_size(kSystemLoadHistoryPath,ec);
    if (!ec && size > kSystemLoadHistoryCompactBytes)
        compactSystemLoadHistory(now);
}

std::string HttpServer::systemLoadHistory(uint64_t periodSeconds) {
    periodSeconds = std::clamp<uint64_t>(periodSeconds,360U,86400U);
    const int64_t cutoff = systemLoadUnixTime()-static_cast<int64_t>(periodSeconds);
    Json::Value output(Json::objectValue);
    output["period_seconds"] = Json::UInt64(periodSeconds);
    Json::Value samples(Json::arrayValue);
    std::lock_guard<std::mutex> guard(systemLoadHistoryDiskMutex());
    std::ifstream file(kSystemLoadHistoryPath, std::ios::binary);
    std::string line;
    while (std::getline(file,line)) {
        Json::Value row;
        if (parseSystemLoadRow(line,row) &&
            row["t"].asInt64() >= std::max(cutoff,systemLoadHistoryStartEpoch_))
            samples.append(std::move(row));
        // The file is a bounded 24-hour ring on disk (max approximately 2 MiB).
        // Refuse oversized/broken data rather than building unbounded JSON.
        if (samples.size() >= 3000U) break;
    }
    output["samples"] = std::move(samples);
    Json::StreamWriterBuilder writer;
    writer["indentation"] = "";
    return Json::writeString(writer,output);
}

  std::string HttpServer::systemMetrics() {
    uint64_t cpuTotal = 0;
    uint64_t cpuIdle = 0;
    {
      std::ifstream statFile("/proc/stat");
      std::string label;
      uint64_t user = 0, nice = 0, system = 0, idle = 0, iowait = 0, irq = 0, softirq = 0, steal = 0;
      if (statFile >> label >> user >> nice >> system >> idle >> iowait >> irq >> softirq >> steal && label == "cpu") {
        cpuIdle = idle + iowait;
        cpuTotal = user + nice + system + idle + iowait + irq + softirq + steal;
      }
    }

    // Sample process and host CPU clocks together. Previously process ticks
    // were captured after the memory/quality/media diagnostics, skewing the
    // two intervals and sometimes making one process exceed total host load.
    std::uint64_t processTicks = 0;
    const bool processReadable = readDvbStreamerCpuTicks(processTicks);
    uint64_t memoryTotal = 0;
    uint64_t memoryAvailable = 0;
    {
      std::ifstream meminfo("/proc/meminfo");
      std::string label;
      uint64_t value = 0;
      std::string unit;
      while (meminfo >> label >> value >> unit) {
        if (label == "MemTotal:") memoryTotal = value;
        if (label == "MemAvailable:") memoryAvailable = value;
      }
    }

    // Lightweight in-process resource telemetry.  This makes a future
    // TasksMax/OOM diagnosis visible in the web UI without requiring shell
    // scripts on a production headend.
    uint64_t processThreads = 0;
    uint64_t processRssKb = 0;
    uint64_t processAnonKb = 0;
    uint64_t processDataKb = 0;
    {
      std::ifstream status("/proc/self/status");
      std::string line;
      while (std::getline(status, line)) {
        if (line.rfind("Threads:", 0) == 0) {
          std::istringstream value(line.substr(8));
          value >> processThreads;
        } else if (line.rfind("VmRSS:", 0) == 0) {
          std::istringstream value(line.substr(6));
          value >> processRssKb;
        } else if (line.rfind("RssAnon:", 0) == 0) {
          std::istringstream value(line.substr(8));
          value >> processAnonKb;
        } else if (line.rfind("VmData:", 0) == 0) {
          std::istringstream value(line.substr(7));
          value >> processDataKb;
        }
      }
    }

    uint64_t mallocArenaBytes = 0;
    uint64_t mallocInUseBytes = 0;
    uint64_t mallocFreeBytes = 0;
    uint64_t mallocMmapBytes = 0;
#if defined(__GLIBC__)
    {
      const struct mallinfo2 info = mallinfo2();
      mallocArenaBytes = static_cast<uint64_t>(info.arena);
      mallocInUseBytes = static_cast<uint64_t>(info.uordblks);
      mallocFreeBytes = static_cast<uint64_t>(info.fordblks);
      mallocMmapBytes = static_cast<uint64_t>(info.hblkhd);
    }
#endif

    uint64_t qualitySampleCount = 0;
    uint64_t qualitySampleObjectBytes = 0;
    uint64_t qualityStringCapacityBytes = 0;
    uint64_t qualityStreamKeyCapacityBytes = 0;
    {
      std::lock_guard<std::mutex> qualityLock(qualityMutex);
      for (const auto& entry : qualitySamples) {
        qualitySampleCount += entry.second.size();
        qualitySampleObjectBytes +=
            static_cast<uint64_t>(entry.second.size()) * sizeof(QualitySample);
        qualityStreamKeyCapacityBytes += static_cast<uint64_t>(entry.first.capacity() + 1);
        for (const auto& sample : entry.second) {
          qualityStringCapacityBytes += static_cast<uint64_t>(sample.status.capacity() + 1);
          qualityStringCapacityBytes += static_cast<uint64_t>(sample.level.capacity() + 1);
          qualityStringCapacityBytes += static_cast<uint64_t>(sample.message.capacity() + 1);
        }
      }
    }

    uint64_t mptsQueueBytes = 0;
    const Json::Value mptsMemory = streamManager.mptsSnapshot();
    for (const auto& output : mptsMemory["outputs"]) {
      mptsQueueBytes += output.get("queue_bytes", Json::UInt64(0)).asUInt64();
    }
    uint64_t processFds = 0;
    {
      std::error_code ec;
      for (std::filesystem::directory_iterator it("/proc/self/fd", ec), end; !ec && it != end; it.increment(ec)) {
        ++processFds;
      }
    }
    uint64_t cgroupPidsCurrent = 0;
    std::string cgroupPidsMax;
    {
      std::ifstream current("/sys/fs/cgroup/pids.current");
      current >> cgroupPidsCurrent;
      std::ifstream maximum("/sys/fs/cgroup/pids.max");
      maximum >> cgroupPidsMax;
    }

    Json::Value root;
    std::lock_guard<std::mutex> lock(metricsMutex);
    double cpuPercent = 0.0;
    const auto now = std::chrono::steady_clock::now();
    if (previousCpuTotal > 0 && cpuTotal > previousCpuTotal && cpuIdle >= previousCpuIdle) {
      const uint64_t totalDelta = cpuTotal - previousCpuTotal;
      const uint64_t idleDelta = cpuIdle - previousCpuIdle;
      cpuPercent = 100.0 * static_cast<double>(totalDelta - std::min(totalDelta, idleDelta)) / totalDelta;
    }
    const bool processDelta=processReadable && previousUiProcessTicks_>0 &&
        processTicks>=previousUiProcessTicks_ && previousCpuTotal>0 &&
        cpuTotal>previousCpuTotal;
    double appCpuPercent=0.0;
    if (processDelta) {
        const std::uint64_t totalDelta = cpuTotal-previousCpuTotal;
        const std::uint64_t idleDelta = cpuIdle>=previousCpuIdle
          ? cpuIdle-previousCpuIdle : totalDelta;
        const std::uint64_t hostBusyDelta =
          totalDelta-std::min(totalDelta,idleDelta);
        // Account for kernel clock quantization and sub-ms sampling skew.
        // A single process cannot consume more than all busy CPU ticks.
        const std::uint64_t processDeltaTicks =
          processTicks-previousUiProcessTicks_;
        appCpuPercent=100.0*static_cast<double>(
          std::min(processDeltaTicks,hostBusyDelta))/
          static_cast<double>(totalDelta);
    }
    if (processReadable) previousUiProcessTicks_=processTicks;
    previousCpuTotal = cpuTotal;
    previousCpuIdle = cpuIdle;
    if (processDelta) root["process_cpu_percent"]=appCpuPercent;
    root["cpu_cores"] = collectLogicalCpuCores(previousUiCoreTicks_);
    const double elapsedSeconds = previousMetricsSample.time_since_epoch().count() == 0
      ? 0.0
      : std::chrono::duration<double>(now - previousMetricsSample).count();
    previousMetricsSample = now;

    root["cpu_percent"] = cpuPercent;
    root["ram_percent"] = memoryTotal == 0
      ? 0.0
      : 100.0 * static_cast<double>(memoryTotal - std::min(memoryTotal, memoryAvailable)) / memoryTotal;
    root["ram_used_mb"] = static_cast<double>(memoryTotal - std::min(memoryTotal, memoryAvailable)) / 1024.0;
    root["ram_total_mb"] = static_cast<double>(memoryTotal) / 1024.0;
    root["gpus"] = collectGpuMetrics();
    const auto processDrm=collectDvbStreamerDrmFdinfo();
    root["process_gpus"]=buildDvbStreamerDrmMetrics(processDrm,
        previousUiDrmEngineNs_,
        previousUiDrmBusyCycles_,previousUiDrmTotalCycles_,elapsedSeconds);
    if (memoryTotal) root["process_ram_percent"]=
        std::clamp(100.0*static_cast<double>(processRssKb)/memoryTotal,0.0,100.0);
    root["system_load_epoch"] = Json::Int64(systemLoadHistoryStartEpoch_);
    root["process_threads"] = Json::UInt64(processThreads);
    root["process_fds"] = Json::UInt64(processFds);
    root["process_rss_mb"] = static_cast<double>(processRssKb) / 1024.0;
    root["process_anon_mb"] = static_cast<double>(processAnonKb) / 1024.0;
    root["process_data_mb"] = static_cast<double>(processDataKb) / 1024.0;
    root["malloc_arena_mb"] = static_cast<double>(mallocArenaBytes) / (1024.0 * 1024.0);
    root["malloc_inuse_mb"] = static_cast<double>(mallocInUseBytes) / (1024.0 * 1024.0);
    root["malloc_free_mb"] = static_cast<double>(mallocFreeBytes) / (1024.0 * 1024.0);
    root["malloc_mmap_mb"] = static_cast<double>(mallocMmapBytes) / (1024.0 * 1024.0);
    root["quality_samples"] = Json::UInt64(qualitySampleCount);
    root["quality_live_mb"] = static_cast<double>(
        qualitySampleObjectBytes + qualityStringCapacityBytes + qualityStreamKeyCapacityBytes) /
        (1024.0 * 1024.0);
    root["http_state_requests"] = Json::UInt64(
        httpStateRequestCount.load(std::memory_order_relaxed));
    root["http_state_last_kb"] = static_cast<double>(
        httpStateLastResponseBytes.load(std::memory_order_relaxed)) / 1024.0;
    root["http_state_total_mb"] = static_cast<double>(
        httpStateResponseBytes.load(std::memory_order_relaxed)) / (1024.0 * 1024.0);
    root["http_metrics_requests"] = Json::UInt64(
        httpMetricsRequestCount.load(std::memory_order_relaxed));
    root["mpts_queue_mb"] = static_cast<double>(mptsQueueBytes) / (1024.0 * 1024.0);
    root["cgroup_pids_current"] = Json::UInt64(cgroupPidsCurrent);
    root["cgroup_pids_max"] = cgroupPidsMax;

    if (lastMemoryDiagLog.time_since_epoch().count() == 0 ||
        now - lastMemoryDiagLog >= std::chrono::seconds(60)) {
      lastMemoryDiagLog = now;
      // 202.67: allocator/HTTP attribution. No media-path state is changed.
      const uint64_t stateRequests = httpStateRequestCount.load(std::memory_order_relaxed);
      const uint64_t stateResponseBytes = httpStateResponseBytes.load(std::memory_order_relaxed);
      const uint64_t stateLastResponseBytes = httpStateLastResponseBytes.load(std::memory_order_relaxed);
      const uint64_t metricsRequests = httpMetricsRequestCount.load(std::memory_order_relaxed);
      const char* stateBypassEnv = std::getenv("DVBSTREAMER5_STATE_API_DIAG_BYPASS");
      const bool stateBypassEnabled =
          stateBypassEnv && *stateBypassEnv && std::strcmp(stateBypassEnv, "0") != 0;
      uint64_t stateWorkerCount = 0;
      {
        std::lock_guard<std::mutex> diagLock(httpDiagMutex);
        stateWorkerCount = static_cast<uint64_t>(httpStateWorkerThreads.size());
      }

      // Optional one-minute trim probe. Disabled by default because malloc_trim()
      // is process-wide and can briefly contend with media allocator activity.
      // Enable only for diagnosis with DVBSTREAMER5_MEMORY_TRIM_DIAG=1.
      bool trimEnabled = false;
      int trimResult = -1;
      uint64_t postTrimRssKb = processRssKb;
      uint64_t postTrimAnonKb = processAnonKb;
      uint64_t postTrimMallocArenaBytes = mallocArenaBytes;
      uint64_t postTrimMallocInUseBytes = mallocInUseBytes;
      uint64_t postTrimMallocFreeBytes = mallocFreeBytes;
#if defined(__GLIBC__)
      const char* trimEnv = std::getenv("DVBSTREAMER5_MEMORY_TRIM_DIAG");
      trimEnabled = trimEnv && *trimEnv && std::strcmp(trimEnv, "0") != 0;
      if (trimEnabled) {
        trimResult = malloc_trim(0);
        const struct mallinfo2 postTrimInfo = mallinfo2();
        postTrimMallocArenaBytes = static_cast<uint64_t>(postTrimInfo.arena);
        postTrimMallocInUseBytes = static_cast<uint64_t>(postTrimInfo.uordblks);
        postTrimMallocFreeBytes = static_cast<uint64_t>(postTrimInfo.fordblks);
        std::ifstream postTrimStatus("/proc/self/status");
        std::string postTrimLine;
        while (std::getline(postTrimStatus, postTrimLine)) {
          if (postTrimLine.rfind("VmRSS:", 0) == 0) {
            std::istringstream value(postTrimLine.substr(6));
            value >> postTrimRssKb;
          } else if (postTrimLine.rfind("RssAnon:", 0) == 0) {
            std::istringstream value(postTrimLine.substr(8));
            value >> postTrimAnonKb;
          }
        }
      }
#endif

      // Collect live native queue occupancy only once per minute. Doing
      // this on every /api/system-metrics request would add avoidable pipeline
      // locking to the media server hot path.
      const Json::Value nativeQueueMemory = streamManager.queueMemorySnapshot();
      const uint64_t mediaQueueBytes = nativeQueueMemory.get("bytes", Json::UInt64(0)).asUInt64();
      const uint64_t mediaQueueCount = nativeQueueMemory.get("queue_count", Json::UInt64(0)).asUInt64();
      const uint64_t mediaQueueMaxBytes = nativeQueueMemory.get("max_queue_bytes", Json::UInt64(0)).asUInt64();
      const std::string mediaQueueMaxName = nativeQueueMemory.get("max_queue_name", "").asString();
      const std::string mediaQueueMaxStream = nativeQueueMemory.get("max_stream_id", "").asString();
      const uint64_t telemetryScratchUsedBytes =
          nativeQueueMemory.get("telemetry_scratch_used_bytes", Json::UInt64(0)).asUInt64();
      const uint64_t telemetryScratchCapacityBytes =
          nativeQueueMemory.get("telemetry_scratch_capacity_bytes", Json::UInt64(0)).asUInt64();
      const uint64_t telemetryScratchMaxCapacityBytes =
          nativeQueueMemory.get("telemetry_scratch_max_capacity_bytes", Json::UInt64(0)).asUInt64();
      const uint64_t telemetryRemainderCapacityBytes =
          nativeQueueMemory.get("telemetry_remainder_capacity_bytes", Json::UInt64(0)).asUInt64();
      const std::string telemetryScratchMaxName =
          nativeQueueMemory.get("telemetry_scratch_max_name", "").asString();
      const std::string telemetryScratchMaxStream =
          nativeQueueMemory.get("telemetry_scratch_max_stream", "").asString();
      const uint64_t managedPipelineCount = nativeQueueMemory.get("managed_pipeline_count", Json::UInt64(0)).asUInt64();
      const uint64_t mediaElementCount = nativeQueueMemory.get("media_element_count", Json::UInt64(0)).asUInt64();
      const uint64_t mediaEndpointCount = nativeQueueMemory.get("media_endpoint_count", Json::UInt64(0)).asUInt64();
      const uint64_t pipelineCreated = nativeQueueMemory.get("pipeline_created", Json::UInt64(0)).asUInt64();
      const uint64_t pipelineFinalized = nativeQueueMemory.get("pipeline_finalized", Json::UInt64(0)).asUInt64();
      const uint64_t sharedDvbBusDropped =
          nativeQueueMemory.get("shared_dvb_bus_dropped", Json::UInt64(0)).asUInt64();
      const uint64_t externalSrtBusDropped =
          nativeQueueMemory.get("external_srt_bus_dropped", Json::UInt64(0)).asUInt64();
      const uint64_t httpRelayForcedDisconnects =
          nativeQueueMemory.get("http_relay_forced_disconnects", Json::UInt64(0)).asUInt64();
      const uint64_t sourceOnlyRestarts = nativeQueueMemory.get("source_only_restarts", Json::UInt64(0)).asUInt64();
      const uint64_t fullPipelineRestarts = nativeQueueMemory.get("full_pipeline_restarts", Json::UInt64(0)).asUInt64();
      const uint64_t sourceReconnectStarted = nativeQueueMemory.get("source_reconnect_started", Json::UInt64(0)).asUInt64();
      const uint64_t sourceReconnectCompleted = nativeQueueMemory.get("source_reconnect_completed", Json::UInt64(0)).asUInt64();
      const uint64_t sourceReconnectSuppressed = nativeQueueMemory.get("source_reconnect_suppressed", Json::UInt64(0)).asUInt64();
      const uint64_t sourceReconnectTimeouts = nativeQueueMemory.get("source_reconnect_timeouts", Json::UInt64(0)).asUInt64();
      const uint64_t sourceReconnectFailed = nativeQueueMemory.get("source_reconnect_failed", Json::UInt64(0)).asUInt64();
      const uint64_t sourceReconnectInflight = nativeQueueMemory.get("source_reconnect_inflight", Json::UInt64(0)).asUInt64();
      const uint64_t autoCbrRaises = nativeQueueMemory.get("auto_cbr_raises", Json::UInt64(0)).asUInt64();
      const std::string autoCbrLastStream = nativeQueueMemory.get("auto_cbr_last_stream", "").asString();
      const uint64_t autoCbrLastMeasuredBitrate = nativeQueueMemory.get("auto_cbr_last_measured_bitrate", Json::UInt64(0)).asUInt64();
      const uint64_t autoCbrLastOldTarget = nativeQueueMemory.get("auto_cbr_last_old_target", Json::UInt64(0)).asUInt64();
      const uint64_t autoCbrLastNewTarget = nativeQueueMemory.get("auto_cbr_last_new_target", Json::UInt64(0)).asUInt64();
      const uint64_t autoCbrConfigSaves = nativeQueueMemory.get("auto_cbr_config_saves", Json::UInt64(0)).asUInt64();
      const uint64_t autoCbrConfigSaveFailed = nativeQueueMemory.get("auto_cbr_config_save_failed", Json::UInt64(0)).asUInt64();
      const uint64_t streamStoppingCount = nativeQueueMemory.get("stream_stopping_count", Json::UInt64(0)).asUInt64();
      const uint64_t streamStartingCount = nativeQueueMemory.get("stream_starting_count", Json::UInt64(0)).asUInt64();
      const uint64_t streamStartWaits = nativeQueueMemory.get("stream_start_waits", Json::UInt64(0)).asUInt64();
      const uint64_t streamStartWaitTimeouts = nativeQueueMemory.get("stream_start_wait_timeouts", Json::UInt64(0)).asUInt64();
      const uint64_t streamFinalizeTimeouts = nativeQueueMemory.get("stream_finalize_timeouts", Json::UInt64(0)).asUInt64();
      const uint64_t streamForcedRetires = nativeQueueMemory.get("stream_forced_retires", Json::UInt64(0)).asUInt64();
      const uint64_t teardownRestartRequests = nativeQueueMemory.get("teardown_restart_requests", Json::UInt64(0)).asUInt64();
      const bool serviceRestartPending = nativeQueueMemory.get("service_restart_pending", false).asBool();
      const uint64_t hlsRebuilds = nativeQueueMemory.get("hls_rebuilds", Json::UInt64(0)).asUInt64();
      const uint64_t hlsRecoverySuppressed = nativeQueueMemory.get("hls_recovery_suppressed", Json::UInt64(0)).asUInt64();
      const uint64_t remapCreated = nativeQueueMemory.get("remap_created", Json::UInt64(0)).asUInt64();
      const uint64_t remapDestroyed = nativeQueueMemory.get("remap_destroyed", Json::UInt64(0)).asUInt64();
      const auto stableUdpMemory = StableUdpOutput::memoryStats();
      std::cerr << "MEMORY DIAG 202.70: rss_mb=" << (static_cast<double>(processRssKb) / 1024.0)
                << " anon_mb=" << (static_cast<double>(processAnonKb) / 1024.0)
                << " data_mb=" << (static_cast<double>(processDataKb) / 1024.0)
                << " malloc_inuse_mb=" << (static_cast<double>(mallocInUseBytes) / (1024.0 * 1024.0))
                << " malloc_free_mb=" << (static_cast<double>(mallocFreeBytes) / (1024.0 * 1024.0))
                << " malloc_arena_mb=" << (static_cast<double>(mallocArenaBytes) / (1024.0 * 1024.0))
                << " malloc_mmap_mb=" << (static_cast<double>(mallocMmapBytes) / (1024.0 * 1024.0))
                << " quality_samples=" << qualitySampleCount
                << " quality_live_mb="
                << (static_cast<double>(qualitySampleObjectBytes + qualityStringCapacityBytes +
                                        qualityStreamKeyCapacityBytes) / (1024.0 * 1024.0))
                << " http_state_calls=" << stateRequests
                << " http_state_workers=" << stateWorkerCount
                << " http_state_last_kb=" << (static_cast<double>(stateLastResponseBytes) / 1024.0)
                << " http_state_total_mb=" << (static_cast<double>(stateResponseBytes) / (1024.0 * 1024.0))
                << " http_metrics_calls=" << metricsRequests
                << " state_bypass=" << (stateBypassEnabled ? 1 : 0)
                << " trim_enabled=" << (trimEnabled ? 1 : 0)
                << " trim_result=" << trimResult
                << " post_trim_rss_mb=" << (static_cast<double>(postTrimRssKb) / 1024.0)
                << " post_trim_anon_mb=" << (static_cast<double>(postTrimAnonKb) / 1024.0)
                << " post_trim_malloc_inuse_mb="
                << (static_cast<double>(postTrimMallocInUseBytes) / (1024.0 * 1024.0))
                << " post_trim_malloc_free_mb="
                << (static_cast<double>(postTrimMallocFreeBytes) / (1024.0 * 1024.0))
                << " post_trim_malloc_arena_mb="
                << (static_cast<double>(postTrimMallocArenaBytes) / (1024.0 * 1024.0))
                << " mpts_queue_mb=" << (static_cast<double>(mptsQueueBytes) / (1024.0 * 1024.0))
                << " media_queue_mb=" << (static_cast<double>(mediaQueueBytes) / (1024.0 * 1024.0))
                << " media_queue_count=" << mediaQueueCount
                << " media_queue_max_mb=" << (static_cast<double>(mediaQueueMaxBytes) / (1024.0 * 1024.0))
                << " media_queue_max=" << (mediaQueueMaxStream.empty() ? "-" : mediaQueueMaxStream)
                << ":" << (mediaQueueMaxName.empty() ? "-" : mediaQueueMaxName)
                << " stable_ring_cap_mb="
                << (static_cast<double>(stableUdpMemory.packetRingCapacityBytes) / (1024.0 * 1024.0))
                << " stable_chunk_mb="
                << (static_cast<double>(stableUdpMemory.queuedChunkPayloadBytes) / (1024.0 * 1024.0))
                << " stable_chunk_cap_mb="
                << (static_cast<double>(stableUdpMemory.queuedChunkCapacityBytes) / (1024.0 * 1024.0))
                << " stable_chunk_count=" << stableUdpMemory.queuedChunkCount
                << " stable_chunk_max_mb="
                << (static_cast<double>(stableUdpMemory.queuedChunkMaxCapacityBytes) / (1024.0 * 1024.0))
                << " stable_remainder_cap_mb="
                << (static_cast<double>(stableUdpMemory.inputRemainderCapacityBytes) / (1024.0 * 1024.0))
                << " stable_cleanstart_cap_mb="
                << (static_cast<double>(stableUdpMemory.cleanStartCapacityBytes) / (1024.0 * 1024.0))
                << " telemetry_scratch_used_mb="
                << (static_cast<double>(telemetryScratchUsedBytes) / (1024.0 * 1024.0))
                << " telemetry_scratch_cap_mb="
                << (static_cast<double>(telemetryScratchCapacityBytes) / (1024.0 * 1024.0))
                << " telemetry_scratch_max_mb="
                << (static_cast<double>(telemetryScratchMaxCapacityBytes) / (1024.0 * 1024.0))
                << " telemetry_scratch_max="
                << (telemetryScratchMaxStream.empty() ? "-" : telemetryScratchMaxStream)
                << ":" << (telemetryScratchMaxName.empty() ? "-" : telemetryScratchMaxName)
                << " telemetry_remainder_cap_mb="
                << (static_cast<double>(telemetryRemainderCapacityBytes) / (1024.0 * 1024.0))
                << " stable_senders=" << stableUdpMemory.senderCount
                << " stable_created=" << stableUdpMemory.senderCreated
                << " stable_destroyed=" << stableUdpMemory.senderDestroyed
                << " pipelines_live=" << managedPipelineCount
                << " pipelines_created=" << pipelineCreated
                << " pipelines_finalized=" << pipelineFinalized
                << " shared_dvb_bus_dropped=" << sharedDvbBusDropped
                << " external_srt_bus_dropped=" << externalSrtBusDropped
                << " http_relay_forced_disconnects=" << httpRelayForcedDisconnects
                << " pipelines_unaccounted="
                << ((pipelineCreated >= pipelineFinalized + managedPipelineCount)
                        ? pipelineCreated - pipelineFinalized - managedPipelineCount : 0)
                << " media_elements=" << mediaElementCount
                << " media_endpoints=" << mediaEndpointCount
                << " remap_live=" << (remapCreated >= remapDestroyed ? remapCreated - remapDestroyed : 0)
                << " remap_created=" << remapCreated
                << " remap_destroyed=" << remapDestroyed
                << " source_restarts=" << sourceOnlyRestarts
                << " full_restarts=" << fullPipelineRestarts
                << " source_reconnect_started=" << sourceReconnectStarted
                << " source_reconnect_completed=" << sourceReconnectCompleted
                << " source_reconnect_suppressed=" << sourceReconnectSuppressed
                << " source_reconnect_timeouts=" << sourceReconnectTimeouts
                << " source_reconnect_failed=" << sourceReconnectFailed
                << " source_reconnect_inflight=" << sourceReconnectInflight
                << " auto_cbr_raises=" << autoCbrRaises
                << " auto_cbr_last_stream=" << (autoCbrLastStream.empty() ? "-" : autoCbrLastStream)
                << " auto_cbr_last_measured_kbps=" << (autoCbrLastMeasuredBitrate / 1000ULL)
                << " auto_cbr_last_old_target_kbps=" << (autoCbrLastOldTarget / 1000ULL)
                << " auto_cbr_last_new_target_kbps=" << (autoCbrLastNewTarget / 1000ULL)
                << " auto_cbr_config_saves=" << autoCbrConfigSaves
                << " auto_cbr_config_save_failed=" << autoCbrConfigSaveFailed
                << " stream_stopping=" << streamStoppingCount
                << " stream_starting=" << streamStartingCount
                << " stream_start_waits=" << streamStartWaits
                << " stream_start_wait_timeouts=" << streamStartWaitTimeouts
                << " stream_finalize_timeouts=" << streamFinalizeTimeouts
                << " stream_forced_retires=" << streamForcedRetires
                << " teardown_restart_requests=" << teardownRestartRequests
                << " service_restart_pending=" << (serviceRestartPending ? 1 : 0)
                << " hls_rebuilds=" << hlsRebuilds
                << " hls_recovery_suppressed=" << hlsRecoverySuppressed
                << " threads=" << processThreads
                << " fds=" << processFds
                << std::endl;
    }

    Json::Value interfaces(Json::arrayValue);
    const auto interfaceAddresses = enumerateNetworkInterfaces();
    std::ifstream netdev("/proc/net/dev");
    std::string line;
    while (std::getline(netdev, line)) {
      const auto colon = line.find(':');
      if (colon == std::string::npos) continue;
      std::string name = line.substr(0, colon);
      name.erase(0, name.find_first_not_of(" \t"));
      name.erase(name.find_last_not_of(" \t") + 1);
      if (name == "lo" || name.empty()) continue;
      std::istringstream values(line.substr(colon + 1));
      uint64_t rxBytes = 0, txBytes = 0;
      if (!(values >> rxBytes)) continue;
      for (int i = 0; i < 7; ++i) {
        uint64_t ignored = 0;
        values >> ignored;
      }
      if (!(values >> txBytes)) continue;
      double rxMbps = 0.0;
      double txMbps = 0.0;
      const auto previous = previousNetworkBytes.find(name);
      if (elapsedSeconds > 0.0 && previous != previousNetworkBytes.end()) {
        rxMbps = static_cast<double>(rxBytes - std::min(rxBytes, previous->second.first)) * 8.0 / elapsedSeconds / 1000000.0;
        txMbps = static_cast<double>(txBytes - std::min(txBytes, previous->second.second)) * 8.0 / elapsedSeconds / 1000000.0;
      }
      previousNetworkBytes[name] = {rxBytes, txBytes};
      Json::Value item;
      item["name"] = name;
      const auto address = std::find_if(interfaceAddresses.begin(), interfaceAddresses.end(), [&name](const NetworkInterface& iface) {
        return iface.name == name;
      });
      item["address"] = address == interfaceAddresses.end() ? "" : address->address;
      item["udp_input_filter"] = address != interfaceAddresses.end() &&
          dvbstreamer5::network::UdpInputFirewall::enabledFor(
              configManager.config, address->address);
      item["rx_mbps"] = rxMbps;
      item["tx_mbps"] = txMbps;
      interfaces.append(item);
    }
    root["interfaces"] = interfaces;
    Json::StreamWriterBuilder writer;
    return Json::writeString(writer, root);
  }

std::string HttpServer::currentState() {
    Json::Value root;
    root["login"] = configManager.config.login;
    root["server_name"] = configManager.config.serverName;
    root["http_port"] = configManager.config.httpPort;
    root["language"] = configManager.config.language;
    root["telegram_token"] = configManager.config.telegramToken;
    root["telegram_chat_id"] = configManager.config.telegramChatId;
    root["srt_vps_vds_optimization"] = configManager.config.srtVpsVdsOptimization;
    root["restart_schedule"] = configManager.config.restartSchedule.toJson();
    Json::Value xmltvConfig(Json::arrayValue);
    for (const auto& source : configManager.config.xmltvSources)
        xmltvConfig.append(source.toJson());
    root["xmltv_sources"] = xmltvConfig;
    // Lightweight virtual EPG tile summaries. Do not serialize 64 services
    // per output into the frequently polled /api/state response.
    Json::Value wisiEpgTiles(Json::arrayValue);
    for (const auto& output : configManager.config.epgUdpOutputs) {
        Json::Value tile;
        tile["id"] = output.id;
        tile["name"] = output.name;
        tile["enabled"] = output.enabled;
        tile["auto_start"] = output.autoStart;
        tile["output_host"] = output.outputHost;
        tile["output_port"] = output.outputPort;
        tile["interface_address"] = output.interfaceAddress;
        tile["mode"] = output.mode;
        tile["bitrate_kbps"] = output.bitrateKbps;
        tile["channel_count"] = Json::UInt(output.services.size());
        wisiEpgTiles.append(std::move(tile));
    }
    root["epg_udp_outputs"] = std::move(wisiEpgTiles);
    Json::Value camClients(Json::arrayValue);
    for (const auto& client : configManager.config.camClients) camClients.append(client.toJson());
    root["cam_clients"] = camClients;
    root["program_version"] = kProgramVersion;
    root["process_uptime_seconds"] = Json::UInt64(
        static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::seconds>(
            std::chrono::steady_clock::now() - startedAt_).count()));
    Json::Value interfaces(Json::arrayValue);
    // V513: advertise lo in the OUTPUT interface selector, too.
    for (const auto& iface : enumerateNetworkInterfaces(true)) {
        Json::Value item;
        item["name"] = iface.name;
        item["address"] = iface.address;
        interfaces.append(item);
    }
    root["interfaces"] = interfaces;
    Json::Value inputInterfaces(Json::arrayValue);
    for (const auto& iface : enumerateNetworkInterfaces(true)) {
        Json::Value item;
        item["name"] = iface.name;
        item["address"] = iface.address;
        inputInterfaces.append(item);
    }
    root["input_interfaces"] = inputInterfaces;
    root["stream_count"] = Json::UInt(configManager.config.streams.size());
    root["active_count"] = Json::UInt(streamManager.activeStreams().size());
    root["ca_manager"] = CardManager::instance().snapshot();
    root["subscriber_filtering_enabled"] = configManager.subscribers.filteringEnabled;
    Json::Value blockedIps(Json::arrayValue);
    for (const auto& ip : configManager.subscribers.blockedIps) blockedIps.append(ip);
    root["blocked_ips"] = blockedIps;
    static const auto transcoderCapabilities = TranscoderModule::inspectCapabilities();
    Json::Value transcoder;
    transcoder["available"] = transcoderCapabilities.available;
    transcoder["video_encoder"] = transcoderCapabilities.videoEncoder;
    transcoder["x264_available"] = transcoderCapabilities.x264Available;
    transcoder["nvenc_available"] = transcoderCapabilities.nvencAvailable;
    transcoder["intel_available"] = transcoderCapabilities.intelAvailable;
    transcoder["intel_hw_decoder_available"] =
        transcoderCapabilities.intelHwDecoderAvailable;
    transcoder["ffmpeg_avc_decoder_available"] =
        transcoderCapabilities.ffmpegAvcDecoderAvailable;
    transcoder["intel_encoder"] = transcoderCapabilities.intelEncoder;
    transcoder["hevc_video_encoder"] = transcoderCapabilities.hevcVideoEncoder;
    transcoder["x265_available"] = transcoderCapabilities.x265Available;
    transcoder["nvenc_hevc_available"] = transcoderCapabilities.nvencHevcAvailable;
    transcoder["intel_hevc_available"] = transcoderCapabilities.intelHevcAvailable;
    transcoder["intel_hevc_encoder"] = transcoderCapabilities.intelHevcEncoder;
    transcoder["audio_encoder"] = transcoderCapabilities.audioEncoder;
    transcoder["aac_encoder"] = transcoderCapabilities.aacEncoder;
    transcoder["mp3_encoder"] = transcoderCapabilities.mp3Encoder;
    transcoder["mp2_encoder_available"] = transcoderCapabilities.mp2EncoderAvailable;
    transcoder["deinterlace"] = transcoderCapabilities.deinterlaceAvailable;
    transcoder["message"] = transcoderCapabilities.message;
    Json::Value missing(Json::arrayValue);
    for (const auto& element : transcoderCapabilities.missingElements) missing.append(element);
    transcoder["missing_elements"] = missing;
    root["transcoder"] = transcoder;
    const auto activeStreamSessions = streamManager.activeStreamSessions();
    // Viewer presence is already tracked by the streaming session registry
    // (HTTP MPEG-TS, HLS logical sessions and other registered protocols).
    // Count only connected sessions; neither a configured output nor a port
    // listener is evidence of a real client.
    std::map<std::string, std::uint64_t> streamViewerConnections;
    for (const auto& session : activeStreamSessions) {
        if (!session.streamId.empty() && session.connections > 0)
            streamViewerConnections[session.streamId] += session.connections;
    }
    std::map<std::string, size_t> streamNumbers;
    std::map<std::string, std::string> streamNames;
    std::set<std::string> configuredStreamIds;
    for (size_t index = 0; index < configManager.config.streams.size(); ++index) {
      const auto& stream = configManager.config.streams[index];
      streamNumbers[stream.id] = index + 1;
      streamNames[stream.id] = stream.name.empty() ? stream.id : stream.name;
      configuredStreamIds.insert(stream.id);
    }
    // Also purge history/UI state for IDs removed by a full config update or
    // rename, not only by the dedicated delete endpoint.
    {
      std::lock_guard<std::mutex> lock(qualityMutex);
      for (auto it = qualitySamples.begin(); it != qualitySamples.end();) {
        if (!configuredStreamIds.count(it->first)) {
          qualityLastCompaction.erase(it->first);
          it = qualitySamples.erase(it);
        } else {
          ++it;
        }
      }
      for (auto it = qualityLastCompaction.begin(); it != qualityLastCompaction.end();) {
        if (!configuredStreamIds.count(it->first)) it = qualityLastCompaction.erase(it);
        else ++it;
      }
    }
    {
      std::lock_guard<std::mutex> lock(caDecodeUiMutex());
      auto& memory = caDecodeUiMemory();
      for (auto it = memory.begin(); it != memory.end();) {
        if (!configuredStreamIds.count(it->first)) it = memory.erase(it);
        else ++it;
      }
    }
    auto sessionToJson = [&](const ActiveStreamSession& session) {
      Json::Value item;
      item["client_ip"] = session.clientIp;
      item["stream_id"] = session.streamId;
      item["stream_number"] = Json::UInt64(streamNumbers[session.streamId]);
      item["stream_name"] = streamNames.count(session.streamId) ? streamNames[session.streamId] : session.streamId;
      item["protocol"] = session.protocol == "mpegts" ? "http" : session.protocol;
      item["client_software"] = session.clientSoftware;
      item["connections"] = Json::UInt64(session.connections);
      item["connected_seconds"] = Json::UInt64(session.connectedSeconds);
      return item;
    };

    auto subscriberStreamClass = [&](const SubscriberConfig& subscriber) -> std::string {
      bool hasHd = false;
      bool hasSd = false;
      for (const auto& streamId : subscriber.streamIds) {
        const auto found = streamNames.find(streamId);
        if (found == streamNames.end()) continue;
        const std::string channelName = toLower(found->second);
        if (channelName.find("hd") != std::string::npos) hasHd = true;
        if (channelName.find("sd") != std::string::npos) hasSd = true;
      }
      if (hasHd && hasSd) return "HD+SD";
      if (hasHd) return "HD";
      if (hasSd) return "SD";
      return "OTHER";
    };
    auto subscriberStreamRank = [](const std::string& streamClass) {
      if (streamClass == "HD") return 0;
      if (streamClass == "HD+SD") return 1;
      if (streamClass == "SD") return 2;
      return 3;
    };

    std::set<std::string> registeredIps;
    for (const auto& subscriber : configManager.subscribers.subscribers) {
      const std::string primaryIp = normalizeIpAddress(subscriber.primaryIp);
      const std::string backupIp = normalizeIpAddress(subscriber.backupIp);
      if (!primaryIp.empty()) registeredIps.insert(primaryIp);
      if (!backupIp.empty()) registeredIps.insert(backupIp);
    }

    Json::Value allSessions(Json::arrayValue);
    Json::Value unknownSessions(Json::arrayValue);
    for (const auto& session : activeStreamSessions) {
      allSessions.append(sessionToJson(session));
      if (!session.clientIp.empty() && registeredIps.count(normalizeIpAddress(session.clientIp)) == 0) {
        unknownSessions.append(sessionToJson(session));
      }
    }
    root["stream_sessions"] = allSessions;
    root["unknown_stream_sessions"] = unknownSessions;

    Json::Value subscribers(Json::arrayValue);
    std::vector<const SubscriberConfig*> sortedSubscribers;
    sortedSubscribers.reserve(configManager.subscribers.subscribers.size());
    for (const auto& subscriber : configManager.subscribers.subscribers) {
      sortedSubscribers.push_back(&subscriber);
    }
    std::stable_sort(sortedSubscribers.begin(), sortedSubscribers.end(),
      [&](const SubscriberConfig* left, const SubscriberConfig* right) {
        return subscriberStreamRank(subscriberStreamClass(*left)) <
               subscriberStreamRank(subscriberStreamClass(*right));
      });
    for (const SubscriberConfig* subscriberPtr : sortedSubscribers) {
      const auto& subscriber = *subscriberPtr;
      Json::Value item = subscriber.toJson();
      item["stream_class"] = subscriberStreamClass(subscriber);
      const size_t activeSessions = streamManager.activeSubscriberSessions(subscriber);
      item["active_sessions"] = Json::UInt64(activeSessions);
      item["session_active"] = activeSessions > 0;
      Json::Value subscriberStreams(Json::arrayValue);
      std::uint64_t longestConnectedSeconds = 0;
      const std::string primaryIp = normalizeIpAddress(subscriber.primaryIp);
      const std::string backupIp = normalizeIpAddress(subscriber.backupIp);
      for (const auto& session : activeStreamSessions) {
        const std::string sessionIp = normalizeIpAddress(session.clientIp);
        const bool matchingIp = sessionIp == primaryIp ||
          (!backupIp.empty() && sessionIp == backupIp);
        const bool assignedStream = std::find(subscriber.streamIds.begin(),
          subscriber.streamIds.end(), session.streamId) != subscriber.streamIds.end();
        if (subscriber.enabled && matchingIp && assignedStream) {
          subscriberStreams.append(sessionToJson(session));
          longestConnectedSeconds = std::max(longestConnectedSeconds, session.connectedSeconds);
        }
      }
      item["connected_seconds"] = Json::UInt64(longestConnectedSeconds);
      item["active_streams"] = subscriberStreams;
      subscribers.append(item);
    }
    root["subscribers"] = subscribers;
    Json::Value streams(Json::arrayValue);
    auto snap = streamManager.snapshot();
    Json::Value listeners(Json::arrayValue);
    std::set<std::string> listenerKeys;
    auto appendListener = [&](const std::string& protocol, const std::string& transport,
                              const std::string& bindAddress, int port, const std::string& owner,
                              const std::string& stateText) {
        const std::string key = protocol + ":" + transport + ":" + bindAddress + ":" + std::to_string(port);
        if (!listenerKeys.insert(key).second) return;
        Json::Value entry;
        entry["protocol"] = protocol;
        entry["transport"] = transport;
        entry["bind"] = bindAddress;
        entry["port"] = port;
        entry["owner"] = owner;
        entry["state"] = stateText;
        listeners.append(entry);
    };
    std::vector<std::pair<int, std::shared_ptr<tcp::acceptor>>> acceptorSnapshot;
    {
        std::lock_guard<std::mutex> lock(acceptorsMutex);
        for (const auto& item : acceptors) acceptorSnapshot.push_back(item);
    }
    for (const auto& [port, listener] : acceptorSnapshot) {
        if (!listener || !listener->is_open()) continue;
        bool hasHttp = port == configManager.config.httpPort;
        bool hasHls = false;
        for (const auto& stream : configManager.config.streams) {
            for (const auto& output : streamOutputs(stream)) {
                const std::string type = normalizedOutputType(output);
                if ((type == "http" || type == "hls") &&
                    streamHttpPort(output, configManager.config.httpPort) == port) {
                    if (type == "http") hasHttp = true;
                    if (type == "hls") hasHls = true;
                }
            }
        }
        if (hasHttp) appendListener("HTTP", "TCP", "0.0.0.0", port, "HTTP server", "LISTEN");
        if (hasHls) appendListener("HLS", "TCP", "0.0.0.0", port, "HLS server", "LISTEN");
    }
    for (const auto& cfg : configManager.config.streams) {
        const auto it = snap.find(cfg.id);
        const bool active = it != snap.end() && it->second && it->second->active.load();
        if (!active) continue;
        for (const auto& output : streamOutputs(cfg)) {
            if (normalizedOutputType(output) != "srt" || toLower(output.outputMode) == "caller") continue;
            const int port = validPortOrDefault(output.outputPort, 7001);
            const std::string bindAddress = output.interfaceAddress.empty() ? "0.0.0.0" : output.interfaceAddress;
            appendListener("SRT", "UDP", bindAddress, port,
                cfg.name.empty() ? cfg.id : cfg.name, "LISTEN");
        }
    }
    root["listeners"] = listeners;
    // Reading FE status is cheap and does not retune the frontend, but several
    // channel tiles may share the exact same DVB input/transponder. Cache one
    // ioctl snapshot per live DVB URI for each /api/state response.
    std::map<std::string, Json::Value> dvbSignalCache;
    std::map<std::pair<int, int>, std::string> dvbCardKeyCache;
    std::map<std::pair<int, int>, dvbstreamer5::media::network::DvbNitInfo> dvbNitCache;
    for (const auto& cfg : configManager.config.streams) {
        Json::Value item = cfg.toJson();
        const std::string configuredInput = normalizeInputUri(cfg.inputUri);
        const bool configuredVdrCiPlus =
            dvbstreamer5::stream_protocols::inputs::isVdrInput(
                toLower(configuredInput), toLower(cfg.inputMode), cfg.testPattern);
        item["ci_plus_input"] = configuredVdrCiPlus;
        item["ci_plus_backend"] = configuredVdrCiPlus ? "vdr-streamdev" : "";
        // The stop request is asynchronous. Expose the real pending state
        // instead of making the UI optimistically claim the stream stopped.
        item["stop_pending"] = streamManager.isStopPending(cfg.id);
        item["stop_force_requested"] =
            streamManager.isForceStopRequested(cfg.id);
        if (snap.count(cfg.id)) {
            auto* streamState = snap.at(cfg.id);
            const bool tileRunning = streamState->active.load();
            item["active"] = tileRunning;
            // Each tile has its own monotonic lifetime. An HTTP/SRT input
            // reconnect or fallback does not reset the timer; a full restart
            // creates a new StreamState and starts a new lifetime.
            const auto tileNow = std::chrono::steady_clock::now();
            const auto tileStart = streamState->startedAt;
            // Stable generation key for the browser: polling must not reset
            // the local second-by-second clock unless the tile was restarted.
            item["running_started_mono_ms"] = Json::UInt64(
                tileRunning && tileStart !=
                    std::chrono::steady_clock::time_point{}
                    ? static_cast<std::uint64_t>(
                        std::chrono::duration_cast<std::chrono::milliseconds>(
                            tileStart.time_since_epoch()).count())
                    : 0ULL);
            item["running_seconds"] = Json::UInt64(
                tileRunning && tileStart !=
                    std::chrono::steady_clock::time_point{} &&
                    tileNow >= tileStart
                    ? static_cast<std::uint64_t>(
                        std::chrono::duration_cast<std::chrono::seconds>(
                            tileNow - tileStart).count())
                    : 0ULL);
            item["status"] = streamState->statusMessage;
            item["using_backup"] = streamState->usingBackup;
            item["active_input_uri"] = cfg.testPattern
                ? "test://bars"
                : (streamState->activeInputUri.empty() ? cfg.inputUri : streamState->activeInputUri);
            item["active_input_label"] = cfg.testPattern
                ? "Тест"
                : (streamState->usingBackup
                    ? (toLower(cfg.backupInputType) == "file" ? "Файл замены" : "Резерв")
                    : "Основной");
            item["bitrate_in_kbps"] = Json::UInt64(streamState->inputBitrate.load() / 1000);
            item["bitrate_out_kbps"] = Json::UInt64(streamState->outputBitrate.load() / 1000);
            item["payload_out_kbps"] = Json::UInt64(streamState->outputPayloadBitrate.load() / 1000);
            item["input_cc_errors"] = Json::UInt64(streamState->inputCcErrorsDelta.load());
            item["output_cc_errors"] = Json::UInt64(streamState->outputCcErrorsDelta.load());
            item["input_cc_errors_total"] = Json::UInt64(streamState->inputCcErrors.load());
            item["output_cc_errors_total"] = Json::UInt64(streamState->outputCcErrors.load());
            const uint64_t caPayloadPackets = streamState->outputTsPayloadPacketsDelta.load();
            const uint64_t caScrambledPackets = streamState->outputTsScrambledPacketsDelta.load();
            const uint64_t caClearPesStarts = streamState->outputTsClearPesStartsDelta.load();
            item["ca_output_payload_packets"] = Json::UInt64(caPayloadPackets);
            item["ca_output_scrambled_packets"] = Json::UInt64(caScrambledPackets);
            item["ca_output_clear_pes_starts"] = Json::UInt64(caClearPesStarts);
            item["ca_output_scrambled_percent"] = caPayloadPackets > 0
                ? (100.0 * static_cast<double>(caScrambledPackets) / static_cast<double>(caPayloadPackets))
                : 0.0;
            // V10.8.501: distinguish TSDecrypt from proven native CA.
            // A cleared scrambling_control bit and a plausible PES prefix
            // are evidence of TS parsing, NOT proof of playable video.
            // Read configured client type, not a try_lock backend snapshot:
            // CA processing must never block the HTTP /api/state poll.
            const bool tsdecryptClient = !cfg.conditionalAccessClient.empty() &&
                std::any_of(configManager.config.camClients.begin(),
                            configManager.config.camClients.end(),
                    [&](const CamClientConfig& cam) {
                        return cam.id == cfg.conditionalAccessClient &&
                               cam.backendId == "tsdecrypt";
                    });
            std::string rawCaDecodeState;
            const bool streamActive = streamState->active.load();
            if (cfg.conditionalAccessClient.empty() && !configuredVdrCiPlus) {
                rawCaDecodeState = "not_applicable";
            } else if (!streamActive) {
                rawCaDecodeState = "offline";
            } else if (streamState->outputBitrate.load() == 0 || caPayloadPackets < 50) {
                rawCaDecodeState = "waiting";
            } else if (tsdecryptClient && caScrambledPackets > 0 &&
                       caClearPesStarts > 0) {
                // Some encrypted TS packets may belong to non-playback PIDs.
                // A/V PES evidence contradicts the blanket "no decode" label,
                // but does not prove the complete programme is playable.
                rawCaDecodeState = "partial";
            } else if (caScrambledPackets > 0) {
                rawCaDecodeState = "scrambled";
            } else if (caClearPesStarts == 0) {
                rawCaDecodeState = "invalid";
            } else {
                rawCaDecodeState = "clear";
            }
            if (tsdecryptClient && rawCaDecodeState == "clear") {
                // No CW, flag, or PES alone confirms playback.
                rawCaDecodeState = "unverified";
            }
            item["ca_stream_viewer_connections"] = Json::UInt64(
                streamViewerConnections[cfg.id]);
            if (tsdecryptClient) {
                // V506: a real client plus repeated positive clear PES output
                // promotes "PES" to "OK" in the dashboard; it persists after
                // disconnect as long as new PES keeps arriving. Fail closed
                // after output loss or a stream generation change.
                rawCaDecodeState = tsdecryptClientDecodeState(
                    cfg.id, item["running_started_mono_ms"].asUInt64(),
                    rawCaDecodeState, streamActive,
                    streamState->outputBitrate.load() > 0 && caPayloadPackets >= 50,
                    caClearPesStarts, streamViewerConnections[cfg.id] > 0);
            }
            item["ca_decode_state"] = smoothCaDecodeState(
                cfg.id, rawCaDecodeState, streamActive, !tsdecryptClient);
            item["cc_errors"] = item["input_cc_errors"];
            item["cc_errors_total"] = item["input_cc_errors_total"];
        } else {
            item["active"] = false;
            item["running_seconds"] = Json::UInt64(0);
            item["running_started_mono_ms"] = Json::UInt64(0);
            item["status"] = "stopped";
            item["using_backup"] = false;
            item["active_input_uri"] = cfg.testPattern ? "test://bars" : cfg.inputUri;
            item["active_input_label"] = cfg.testPattern ? "Тест" : "Основной";
            item["bitrate_in_kbps"] = Json::UInt64(0);
            item["bitrate_out_kbps"] = Json::UInt64(0);
            item["input_cc_errors"] = Json::UInt64(0);
            item["output_cc_errors"] = Json::UInt64(0);
            item["input_cc_errors_total"] = Json::UInt64(0);
            item["output_cc_errors_total"] = Json::UInt64(0);
            item["ca_output_payload_packets"] = Json::UInt64(0);
            item["ca_output_scrambled_packets"] = Json::UInt64(0);
            item["ca_output_clear_pes_starts"] = Json::UInt64(0);
            item["ca_output_scrambled_percent"] = 0.0;
            item["ca_decode_state"] =
                (cfg.conditionalAccessClient.empty() && !configuredVdrCiPlus)
                    ? "not_applicable" : "offline";
            item["cc_errors"] = Json::UInt64(0);
            item["cc_errors_total"] = Json::UInt64(0);
        }
        if(cfg.hardwareCiDevice>=0){
            item["hardware_ci"]=Json::Value(Json::objectValue);
            item["hardware_ci"]["status"]="offline";
            if(snap.count(cfg.id)&&snap.at(cfg.id)&&snap.at(cfg.id)->hardwareCi)
                item["hardware_ci"]=snap.at(cfg.id)->hardwareCi->snapshot();
        }
        item["epg_enabled"] = cfg.epgEnabled;
        item["epg_available"] = false;
        item["epg_event_count"] = 0;
        if (cfg.epgEnabled && snap.count(cfg.id) && snap.at(cfg.id) &&
            snap.at(cfg.id)->epgCollector) {
            const auto epgSnapshot = snap.at(cfg.id)->epgCollector->snapshot(96);
            item["epg_service_id"] = epgSnapshot.serviceId;
            item["epg_sections"] = Json::UInt64(epgSnapshot.sectionsParsed);
            item["epg_event_count"] = static_cast<Json::UInt>(
                epgSnapshot.events.size());
            item["epg_available"] = !epgSnapshot.events.empty();

            const std::int64_t epgNow =
                std::chrono::duration_cast<std::chrono::seconds>(
                    std::chrono::system_clock::now().time_since_epoch()).count();
            const dvbstreamer5::media::epg::DvbEpgEvent* currentEpg = nullptr;
            const dvbstreamer5::media::epg::DvbEpgEvent* nextEpg = nullptr;
            for (const auto& event : epgSnapshot.events) {
                const std::int64_t eventEnd =
                    event.startUtc +
                    static_cast<std::int64_t>(event.durationSeconds);
                if (!currentEpg &&
                    event.startUtc <= epgNow && epgNow < eventEnd) {
                    currentEpg = &event;
                }
                if (!nextEpg && event.startUtc > epgNow) {
                    nextEpg = &event;
                }
            }
            const auto appendSummary =
                [](Json::Value& target,
                   const dvbstreamer5::media::epg::DvbEpgEvent* event) {
                    if (!event) return;
                    target["event_id"] = event->eventId;
                    target["start_utc"] = Json::Int64(event->startUtc);
                    target["end_utc"] = Json::Int64(
                        event->startUtc +
                        static_cast<std::int64_t>(event->durationSeconds));
                    target["title"] = event->title;
                };
            appendSummary(item["epg_now"], currentEpg);
            appendSummary(item["epg_next"], nextEpg);
        }

        // Display disk-restored EPG even for offline/OnDemand tiles.
        // Keep DVB priority when a live input already has a schedule.
        if (cfg.epgEnabled && (cfg.epgMode == "xmltv" ||
            !item["epg_available"].asBool())) {
            const auto selected = streamManager.epgSnapshot(cfg.id);
            if (selected.get("available", false).asBool()) {
                item["epg_available"] = true;
                item["epg_event_count"] = selected.isMember("events")
                    ? selected["events"].size() : 0;
                item["epg_now"] = selected["now"];
                item["epg_next"] = selected["next"];
                item["epg_source"] = selected.get("source", "none");
                item["epg_cached"] = !snap.count(cfg.id) ||
                    !snap.at(cfg.id) || !snap.at(cfg.id)->epgCollector;
            }
        }
        const bool configuredDvb = DvbSatellite::isDvbUri(cfg.inputUri);
        item["dvb_input"] = configuredDvb;
        if (configuredDvb) {
            DvbSatelliteParams configuredDvbParams;
            std::string configuredDvbError;
            if (DvbSatellite::parseUri(cfg.inputUri, configuredDvbParams, configuredDvbError)) {
                item["dvb_adapter"] = configuredDvbParams.adapter;
                item["dvb_frontend"] = configuredDvbParams.frontend;
                const auto frontendKey = std::make_pair(configuredDvbParams.adapter,
                                                        configuredDvbParams.frontend);
                auto cachedCard = dvbCardKeyCache.find(frontendKey);
                if (cachedCard == dvbCardKeyCache.end()) {
                    cachedCard = dvbCardKeyCache.emplace(frontendKey,
                        physicalDvbCardKey(frontendKey.first, frontendKey.second)).first;
                }
                item["dvb_card_key"] = cachedCard->second;
                auto cachedNit = dvbNitCache.find(frontendKey);
                if (cachedNit == dvbNitCache.end()) {
                    cachedNit = dvbNitCache.emplace(frontendKey,
                        streamManager.dvbNitInfo(frontendKey.first, frontendKey.second)).first;
                }
                item["dvb_nit_network_name"] = cachedNit->second.networkName;
                item["dvb_nit_orbital_position"] = cachedNit->second.orbitalPosition;
                item["dvb_stream_id"] = configuredDvbParams.streamId;
                item["dvb_diseqc_source"] = configuredDvbParams.diseqcSource;
                item["dvb_unicable_mode"] = configuredDvbParams.unicableMode;
                item["dvb_unicable_user_band"] = configuredDvbParams.unicableUserBand;
                item["dvb_unicable_frequency_khz"] = configuredDvbParams.unicableFrequencyKHz;
                item["dvb_unicable_position"] = configuredDvbParams.unicablePosition;
                item["dvb_unicable_pin"] = configuredDvbParams.unicablePin;
            }
        }
        item["dvb_signal_available"] = false;
        item["dvb_locked"] = false;
        item["dvb_lock_inferred_from_ts"] = false;
        item["dvb_transport_recent"] = false;
        item["dvb_frontend_lock_known"] = false;
        item["dvb_signal"] = 0;
        item["dvb_quality"] = 0;
        item["dvb_quality_estimated"] = false;
        if (configuredDvb && item.get("active", false).asBool() &&
            !item.get("using_backup", false).asBool() && !cfg.testPattern) {
            const std::string liveDvbUri = item.get("active_input_uri", cfg.inputUri).asString();
            if (DvbSatellite::isDvbUri(liveDvbUri)) {
                auto cached = dvbSignalCache.find(liveDvbUri);
                if (cached == dvbSignalCache.end()) {
                    cached = dvbSignalCache.emplace(
                        liveDvbUri, DvbSatellite::signalFromUri(liveDvbUri)).first;
                }
                const Json::Value& dvbStats = cached->second;
                item["dvb_signal_available"] = dvbStats.get("available", false).asBool();
                item["dvb_locked"] = dvbStats.get("locked", false).asBool();
                item["dvb_lock_inferred_from_ts"] =
                    dvbStats.get("lock_inferred_from_ts", false).asBool();
                item["dvb_transport_recent"] =
                    dvbStats.get("transport_recent", false).asBool();
                item["dvb_frontend_lock_known"] =
                    dvbStats.get("frontend_lock_known", false).asBool();
                item["dvb_signal"] = dvbStats.get("signal", 0).asInt();
                item["dvb_quality"] = dvbStats.get("quality", 0).asInt();
                item["dvb_quality_estimated"] = dvbStats.get("quality_estimated", false).asBool();
                item["dvb_frontend_name"] = dvbStats.get("frontend_name", "");
                item["dvb_frontend_model"] = dvbStats.get("frontend_model", "");
                item["dvb_driver_mode"] = dvbStats.get("driver_mode", -1).asInt();
                item["dvb_driver_mode_name"] = dvbStats.get("driver_mode_name", "unknown");
                if (dvbStats.isMember("signal_db")) item["dvb_signal_db"] = dvbStats["signal_db"];
                if (dvbStats.isMember("cnr_db")) item["dvb_cnr_db"] = dvbStats["cnr_db"];
            }
        }

        item["ca"] = CardManager::instance().streamState(cfg.id);

        Json::Value links(Json::arrayValue);
        for (const auto& output : streamOutputs(cfg)) {
            Json::Value link;
            link["output_type"] = normalizedOutputType(output);
            link["output_mode"] = output.outputMode;
            link["output_host"] = output.outputHost;
            link["output_port"] = output.outputPort;
            link["interface_address"] = output.interfaceAddress;
            link["url"] = streamLink(output, configManager.config.httpPort);
            links.append(link);
        }
        item["vlc_links"] = links;
        item["vlc_link"] = links.size() == 0 ? "" : links[0].get("url", "").asString();
        recordQualitySample(cfg, item);
        streams.append(item);
    }
    root["streams"] = streams;
    Json::StreamWriterBuilder writer;
    return Json::writeString(writer, root);
}

