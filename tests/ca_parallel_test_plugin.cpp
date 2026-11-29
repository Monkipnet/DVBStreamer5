#include "ca/CaBackendPluginApi.h"
#include <atomic>
#include <condition_variable>
#include <cstring>
#include <mutex>

namespace {
std::mutex mutex;
std::condition_variable cv;
bool releaseSlow = false;
std::atomic<unsigned> entered{0}, stopped{0}, activeSlow{0}, violations{0};
void* create(const dvbstreamer5_ca_host_api_v1*) { return &entered; }
void destroy(void*) {}
int open(void*, const dvbstreamer5_ca_reader_info_v1*, char*, size_t) { return 0; }
void close(void*, const char*) { if (activeSlow) ++violations; }
int start(void*, const char*, const dvbstreamer5_ca_service_info_v1*, char*, size_t) { return 0; }
void stop(void*, const char* id) {
    if (std::strcmp(id, "slow") == 0) {
        if (activeSlow) ++violations;
        ++stopped;
    }
}
int process(void*, const char* id, uint8_t*, size_t size, dvbstreamer5_ca_ts_result_v1* r) {
    if (std::strcmp(id, "slow") == 0) {
        std::unique_lock<std::mutex> lock(mutex);
        ++activeSlow;
        ++entered;
        cv.wait(lock, [] { return releaseSlow; });
        --activeSlow;
    }
    r->packets_seen = size / 188;
    r->packets_clear = r->packets_seen;
    return 0;
}
const dvbstreamer5_ca_backend_api_v1 api = {
    DVBSTREAMER5_CA_BACKEND_ABI_V1, "parallel-test", "Test only", "test",
    DVBSTREAMER5_CA_CAP_TS_INPLACE | DVBSTREAMER5_CA_CAP_MULTI_SERVICE |
    DVBSTREAMER5_CA_CAP_PARALLEL_TS,
    create, destroy, open, close, start, stop, process, nullptr
};
}
extern "C" const dvbstreamer5_ca_backend_api_v1* dvbstreamer5_ca_backend_get_api_v1() { return &api; }
extern "C" unsigned test_entered() { return entered.load(); }
extern "C" unsigned test_stopped() { return stopped.load(); }
extern "C" unsigned test_violations() { return violations.load(); }
extern "C" void test_hold() { std::lock_guard<std::mutex> lock(mutex); releaseSlow = false; }
extern "C" void test_release() { { std::lock_guard<std::mutex> lock(mutex); releaseSlow = true; } cv.notify_all(); }
