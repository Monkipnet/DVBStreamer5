#include "CaBackend.h"
#include <array>
#include <chrono>
#include <cstdlib>
#include <dlfcn.h>
#include <filesystem>
#include <future>
#include <iostream>
#include <thread>
#include <vector>
using namespace std::chrono_literals;

static void require(bool ok, const char* message) {
    if (!ok) { std::cerr << message << std::endl; std::abort(); }
}
int main(int argc, char** argv) {
    require(argc == 2, "plugin path required");
    const auto directory = std::filesystem::path(argv[1]).parent_path().string();
    setenv("DVBSTREAMER5_CA_PLUGIN_DIR", directory.c_str(), 1);
    setenv("DVBSTREAMER5_INSTANCE_ID", "ca-test", 1);
    void* handle = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    require(handle != nullptr, "test plugin load");
    auto entered = reinterpret_cast<unsigned(*)()>(dlsym(handle, "test_entered"));
    auto stopped = reinterpret_cast<unsigned(*)()>(dlsym(handle, "test_stopped"));
    auto violations = reinterpret_cast<unsigned(*)()>(dlsym(handle, "test_violations"));
    auto hold = reinterpret_cast<void(*)()>(dlsym(handle, "test_hold"));
    auto release = reinterpret_cast<void(*)()>(dlsym(handle, "test_release"));
    require(entered && stopped && violations && hold && release, "test symbols");
    auto& manager = CaBackendManager::instance();
    CaBackendReaderBinding reader;
    reader.key = "test-reader";
    reader.backendId = "parallel-test";
    auto start = [&](const std::string& id) {
        StreamConfig s{}; s.id = id; s.name = id;
        return manager.startService(s, reader);
    };
    auto process = [&](const std::string& id) {
        std::array<uint8_t,188> ts{}; ts[0] = 0x47;
        auto before = ts;
        return manager.processTransport(id, ts.data(), ts.size()) && ts == before;
    };
    for (unsigned count : {1u, 5u, 20u, 60u}) {
        require(start("slow"), "start slow session");
        for (unsigned i=1;i<count;++i) require(start("fast"+std::to_string(i)), "start fast");
        hold();
        auto prior = entered();
        auto slow = std::async(std::launch::async, [&] { return process("slow"); });
        auto deadline = std::chrono::steady_clock::now()+2s;
        while (entered()==prior && std::chrono::steady_clock::now()<deadline) std::this_thread::sleep_for(1ms);
        require(entered()==prior+1, "slow callback did not enter");
        std::vector<std::future<bool>> fast;
        for (unsigned i=1;i<count;++i) fast.push_back(std::async(std::launch::async, [&,i] {return process("fast"+std::to_string(i));}));
        for (auto& task : fast) require(task.wait_for(2s)==std::future_status::ready && task.get(), "fast session blocked");
        auto priorStops = stopped();
        auto stop = std::async(std::launch::async, [&] { manager.stopService("slow"); });
        deadline = std::chrono::steady_clock::now()+2s;
        bool stopping = false;
        while (std::chrono::steady_clock::now()<deadline) {
            if (manager.streamState("slow").get("stopping",false).asBool()) { stopping=true; break; }
            std::this_thread::sleep_for(1ms);
        }
        require(stopping && stopped()==priorStops, "stop did not drain active call");
        require(!start("slow"), "replacement started before drain");
        manager.configure({});
        require(stop.wait_for(20ms)==std::future_status::timeout, "stop returned prematurely");
        release();
        require(slow.get(), "slow TS changed");
        stop.get();
        require(stopped()==priorStops+1 && violations()==0, "unsafe teardown");
        require(start("slow"), "restart after drain");
        require(process("slow"), "replacement TS");
        manager.stopAll();
        std::cout << "PASS sessions=" << count << std::endl;
    }
    dlclose(handle);
}
