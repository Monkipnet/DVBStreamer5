// Imported from Monkipnet/Tvstreamer_sat@f9af8f699455c9f16076734785b224d73eea5b23.
// Changes here are limited to the DVBStreamer5 CA ABI/name adaptation
// and removal of the artificial per-reader service-session limit.
#include "../../CaBackendPluginApi.h"
#include "NewcamdClient.h"
#include "IrdetoCwBufferPolicy.h"
#include "CwGenerationBoundary.h"
#include "TsIntegrityMonitor.h"
#include "SharedCwBroker.h"
extern "C" {
#include <dvbcsa/dvbcsa.h>
}
#include <jsoncpp/json/json.h>
#include <openssl/sha.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace {

constexpr size_t kTsPacketSize = 188;
constexpr uint16_t kNullPid = 0x1FFF;

bool caDiagnosticsEnabled() {
    static const bool enabled = [] {
        const char* value = std::getenv("DVBSTREAMER5_CA_DIAGNOSTICS");
        if (!value || !*value) value = std::getenv("DVBSTREAMER5_DVB_DIAGNOSTICS");
        return value && *value && std::strcmp(value, "0") != 0;
    }();
    return enabled;
}

// Explicitly opt in on a test server. Production defaults to V10.8.235.
bool tsIntegrityMonitorEnabled() {
    static const bool enabled = [] {
        const char* value = std::getenv("DVBSTREAMER5_CA_TS_MONITOR");
        return value && std::strcmp(value, "1") == 0;
    }();
    return enabled;
}

bool irdetoCwBufferEnabled() {
    static const bool enabled = [] {
        const char* value = std::getenv("DVBSTREAMER5_IRDETO_CW_BUFFER");
        return value && std::strcmp(value, "1") == 0;
    }();
    return enabled;
}

bool sharedCwBrokerEnabled() {
    static const bool enabled = [] {
        const char* p = std::getenv("DVBSTREAMER5_SHARED_CW_BROKER");
        return p && std::strcmp(p, "1") == 0;
    }();
    return enabled;
}

struct EcmDescriptor {
    uint16_t pid = kNullPid;
    uint16_t caid = 0;
    uint32_t provid = 0;
    bool operator<(const EcmDescriptor& other) const {
        if (pid != other.pid) return pid < other.pid;
        if (caid != other.caid) return caid < other.caid;
        return provid < other.provid;
    }
    bool operator==(const EcmDescriptor& other) const {
        return pid == other.pid && caid == other.caid && provid == other.provid;
    }
};

struct SectionAssembler {
    std::vector<uint8_t> bytes;
    size_t expected = 0;
    std::vector<std::vector<uint8_t>> push(const uint8_t* payload, size_t size, bool payloadStart) {
        std::vector<std::vector<uint8_t>> sections;
        if (!payload || size == 0) return sections;
        size_t pos = 0;
        if (payloadStart) {
            const uint8_t pointer = payload[0];
            pos = 1;
            if (!bytes.empty() && pointer > 0 && pos + pointer <= size) {
                append(payload + pos, pointer, sections);
            }
            bytes.clear();
            expected = 0;
            pos = std::min(size, static_cast<size_t>(1) + pointer);
        }
        if (pos < size) append(payload + pos, size - pos, sections);
        return sections;
    }
private:
    void append(const uint8_t* data, size_t size, std::vector<std::vector<uint8_t>>& sections) {
        size_t pos = 0;
        while (pos < size) {
            if (bytes.empty() && data[pos] == 0xFF) break;
            const size_t needHeader = expected == 0 && bytes.size() < 3 ? 3 - bytes.size() : 0;
            const size_t chunk = needHeader ? std::min(needHeader, size - pos)
                : (expected ? std::min(expected - bytes.size(), size - pos) : size - pos);
            bytes.insert(bytes.end(), data + pos, data + pos + chunk);
            pos += chunk;
            if (expected == 0 && bytes.size() >= 3) {
                expected = 3 + (((bytes[1] & 0x0F) << 8) | bytes[2]);
                if (expected < 3 || expected > 4096) {
                    bytes.clear();
                    expected = 0;
                    break;
                }
            }
            if (expected > 0 && bytes.size() >= expected) {
                sections.push_back(bytes);
                bytes.clear();
                expected = 0;
            }
        }
    }
};

struct ControlWordSlot {
    dvbcsa_key_t* scalarKey = nullptr;
    struct dvbcsa_bs_key_s* bsKey = nullptr;
    bool valid = false;
    uint8_t activeEcmMode = 0;
    uint64_t updates = 0;
    std::array<uint8_t, 8> lastReceivedCw{};
    bool haveLastReceivedCw = false;
    uint8_t lastReceivedEcmMode = 0;
    std::array<uint8_t, 8> pendingCw{};
    bool pendingValid = false;
    uint8_t pendingEcmMode = 0;
    ControlWordSlot() {
        scalarKey = dvbcsa_key_alloc();
        bsKey = dvbcsa_bs_key_alloc();
    }
    ~ControlWordSlot() {
        if (scalarKey) dvbcsa_key_free(scalarKey);
        if (bsKey) dvbcsa_bs_key_free(bsKey);
    }
    ControlWordSlot(const ControlWordSlot&) = delete;
    ControlWordSlot& operator=(const ControlWordSlot&) = delete;
};

struct DvbcsaBatchScratch {
    std::vector<struct dvbcsa_bs_batch_s> even;
    std::vector<struct dvbcsa_bs_batch_s> odd;
    size_t evenCount = 0;
    size_t oddCount = 0;

    DvbcsaBatchScratch() {
        const size_t capacity = std::max<size_t>(1, dvbcsa_bs_batch_size());
        // One extra sentinel entry is required by dvbcsa_bs_decrypt().
        even.resize(capacity + 1);
        odd.resize(capacity + 1);
    }

    size_t capacity() const { return even.empty() ? 0 : even.size() - 1; }
};

// Diagnostic-only probe for validating decrypted PUSI payloads.  It stores
// one encrypted payload copy so we can test the opposite parity without ever
// exposing control-word bytes or altering the output stream.
struct CsaVerifyProbe {
    uint8_t* decryptedPayload = nullptr;
    size_t payloadSize = 0;
    uint16_t pid = 0;
    uint8_t scramblingControl = 0;
    std::array<uint8_t, kTsPacketSize - 4> encryptedPayload{};
};

struct ServiceBinding {
    mutable std::mutex mutex;
    std::string clientKey;
    uint16_t serviceId = 0;
    uint16_t pmtPid = kNullPid;
    uint16_t defaultCaid = 0;
    uint32_t defaultProvid = 0;
    std::set<EcmDescriptor> ecmPids;
    std::set<EcmDescriptor> emmPids;
    bool catRoutingAnnounced = false;
    // Elementary/PCR PIDs belonging to this selected service.  In full-MPTS
    // mode the CA hook sees the transponder before software service filtering,
    // so never apply this service's CW to scrambled packets of other services.
    std::set<uint16_t> servicePayloadPids;
    bool pmtRoutingAnnounced = false;
    std::map<uint16_t, SectionAssembler> assemblers;
    std::set<std::string> sentEcms;
    std::set<uint16_t> pendingEcmIds;
    std::map<uint16_t, uint64_t> pendingEcmStartedMs;
    ControlWordSlot even;
    ControlWordSlot odd;
    DvbcsaBatchScratch csaBatch;
    std::string lastSuccessfulEcmSignature;
    uint64_t ecmRequests = 0;
    uint64_t cwUpdates = 0;
    // Passive health counters, scoped to this service and never used to select CW.
    uint64_t healthCwReplies = 0;
    uint64_t healthNoCwReplies = 0;
    uint64_t healthLastCwMs = 0;
    uint64_t healthWaitingSinceMs = 0;
    uint64_t healthLastWaitingLogMs = 0;

    // Irdeto ECMs on one service can rotate through several CHIDs.  OSCam/Astra
    // only keeps using the CHID that actually returns a valid CW.  Track that
    // selection per service and temporarily suppress rejected CHIDs so the
    // client can advance to the subscribed one instead of hammering the first
    // unsubscribed ECM forever.
    bool irdetoChidSelected = false;
    uint16_t selectedIrdetoChid = 0;
    std::map<uint16_t, uint64_t> rejectedIrdetoChidUntilMs;

    // Independent from CA_DIAGNOSTICS and from the experimental CW buffer.
    std::unique_ptr<dvbstreamer5::ca::newcamd::TsIntegrityMonitor> tsMonitor;
    dvbstreamer5::ca::newcamd::TsIntegrityMonitor::Counters tsMonitorPrevious{};
    uint64_t tsMonitorLastLogMs = 0;

    uint64_t diagLastLogMs = 0;
    uint64_t diagCalls = 0;
    uint64_t diagUnalignedBuffers = 0;
    uint64_t diagBadSyncPackets = 0;
    uint64_t diagTeiPackets = 0;
    uint64_t diagBadAdaptationPackets = 0;
    uint64_t diagPayloadPackets = 0;
    uint64_t diagNonModulo8Payloads = 0;
    uint64_t diagScrambledPackets = 0;
    uint64_t diagScrambledNonModulo8Payloads = 0;
    uint64_t diagBsFullChunks = 0;
    uint64_t diagBsTailChunks = 0;
    uint64_t diagScalarTailPackets = 0;
    uint64_t diagIcamForcedBitsliceChunks = 0;
    uint64_t diagDecryptEvenPackets = 0;
    uint64_t diagDecryptOddPackets = 0;
    uint64_t diagPusiChecked = 0;
    uint64_t diagPesOk = 0;
    uint64_t diagPesBad = 0;
    uint64_t diagParitySwapPesOk = 0;
    uint64_t diagParitySwapEvenToOdd = 0;
    uint64_t diagParitySwapOddToEven = 0;
    bool icamModeLogged = false;
    uint8_t fastEcmObservedParity = 0; // MPEG-TS scrambling_control: 2=EVEN, 3=ODD
    uint64_t fastEcmPendingActivations = 0;
    uint64_t fastEcmBoundaryDrainedPackets = 0;
    uint64_t fastEcmIgnoredHalves = 0;
    uint64_t fastEcmStages = 0;
    uint64_t fastEcmZeroCwSkips = 0;
    uint64_t ordinaryVideoGuardZeroSkips = 0;
    uint64_t fastEcmUnchangedCwSkips = 0;
    // Service-private, parity-specific Irdeto CW cache; never shared
    // between services, even when all use a single physical smartcard.
    uint8_t irdetoObservedTsc = 0;
    uint64_t irdetoCwStages = 0;
    uint64_t irdetoCwActivations = 0;
    uint64_t irdetoZeroSkips = 0;
    uint64_t irdetoSameCwSkips = 0;
    uint16_t diagVerifySamplePid = 0;
    uint16_t diagSamplePid = 0;
    uint8_t diagSampleScrambling = 0;
    uint8_t diagSampleAdaptation = 0;
    uint16_t diagSamplePayload = 0;
    uint8_t diagSampleCc = 0;
    bool diagSamplePusi = false;
    bool diagSampleTei = false;
};

struct EcmQueueItem {
    std::string streamId;
    uint16_t serviceId = 0;
    uint16_t caid = 0;
    uint32_t provid = 0;
    uint16_t ecmPid = 0;
    std::vector<uint8_t> section;
    std::string signature;
    uint64_t queuedMs = 0;
    bool isIrdeto = false;
    bool hasIrdetoChid = false;
    uint16_t irdetoChid = 0;
};

struct EmmQueueItem {
    std::string streamId;
    uint16_t serviceId = 0;
    EcmDescriptor descriptor;
    std::vector<uint8_t> section;
    std::string signature;
    uint64_t queuedMs = 0;
};

struct NewcamdSession {
    std::unique_ptr<NewcamdClient> client;
    std::atomic<bool> connected{false};
    std::string lastError;

    // Astra-style Newcamd scheduler: exactly one ECM transaction is in flight
    // on this TCP connection. Other services wait here. For a service that is
    // already queued, a newer ECM replaces the stale queued one.
    std::mutex ecmMutex;
    std::deque<EcmQueueItem> ecmQueue;
    bool ecmInFlight = false;
    uint16_t currentMessageId = 0;
    std::string currentStreamId;
    uint16_t currentEcmPid = 0;
    uint64_t currentStartedMs = 0;
    std::string currentSignature;
    uint8_t currentEcmMode = 0;
    uint8_t currentEcmTableId = 0;
    bool currentIsIrdeto = false;
    bool currentHasIrdetoChid = false;
    uint16_t currentIrdetoChid = 0;
    dvbstreamer5::ca::newcamd::SharedCwBroker::Key brokerKey;
    bool brokerReplay = false;
    bool brokerHaveEven = false;
    std::array<uint8_t, 8> brokerEven{};
    std::function<void(uint16_t, uint8_t, uint8_t, const uint8_t*)> keyDispatch;

    ~NewcamdSession() {
        volatile uint8_t* secret = brokerEven.data();
        for (size_t i = 0; i < brokerEven.size(); ++i) secret[i] = 0;
        if (client) {
            client->set_key_update_callback({});
            client.reset();
        }
    }
};

struct ReaderConfig {
    std::string host = "127.0.0.1";
    int port = 15000;
    std::string user = "user";
    std::string pass = "pass";
    std::string des = "0102030405060708091011121314";
    uint16_t caid = 0;
    uint32_t provid = 0;
};

struct NewcamdAuSession {
    std::unique_ptr<NewcamdClient> client;
    std::atomic<bool> connected{false};
    std::mutex mutex;
    std::deque<EmmQueueItem> emmQueue;
    bool emmInFlight = false;
    uint16_t currentMessageId = 0;
    uint8_t currentTableId = 0;
    std::string currentSignature;
    std::string currentStreamId;
    uint64_t currentStartedMs = 0;
    std::map<std::string, uint64_t> recentEmms;
    uint64_t emmSent = 0;
    uint64_t emmAcked = 0;
    uint64_t emmDuplicateDrops = 0;
    uint64_t emmQueueDrops = 0;
    uint64_t emmFilterDrops = 0;
    uint64_t emmSendErrors = 0;

    ~NewcamdAuSession() {
        if (client) {
            client->set_emm_ack_callback({});
            client.reset();
        }
    }
};

struct CwReplayTask {
    std::weak_ptr<NewcamdSession> session;
    uint8_t table = 0;
    dvbstreamer5::ca::newcamd::SharedCwBroker::Pair pair;
};

struct NewcamdInstance {
    // Cached CWs are dispatched outside the TS-processing thread. Calling a
    // service callback directly from pump_ecm_queue would deadlock on the
    // already-held service mutex during packet processing.
    std::mutex replayMutex;
    std::condition_variable replayCv;
    std::deque<CwReplayTask> replayQueue;
    bool replayStopping = false;
    std::thread replayWorker;

    NewcamdInstance() {
        if (!sharedCwBrokerEnabled()) return;
        replayWorker = std::thread([this] {
            while (true) {
                CwReplayTask task;
                {
                    std::unique_lock<std::mutex> lock(replayMutex);
                    replayCv.wait(lock, [this] {
                        return replayStopping || !replayQueue.empty();
                    });
                    if (replayStopping) break;
                    task = std::move(replayQueue.front());
                    replayQueue.front().pair.wipe();
                    replayQueue.pop_front();
                }
                if (auto session = task.session.lock()) {
                    const auto callback = session->keyDispatch;
                    if (callback) {
                        callback(0xffff, task.table, 0, task.pair.even.data());
                        callback(0xffff, task.table, 1, task.pair.odd.data());
                    }
                }
                task.pair.wipe();
            }
        });
    }
    ~NewcamdInstance() {
        {
            std::lock_guard<std::mutex> lock(replayMutex);
            replayStopping = true;
            for (auto& task : replayQueue) task.pair.wipe();
            replayQueue.clear();
        }
        replayCv.notify_all();
        if (replayWorker.joinable()) replayWorker.join();
    }
    void postReplay(const std::shared_ptr<NewcamdSession>& session,
                    uint8_t table,
                    const dvbstreamer5::ca::newcamd::SharedCwBroker::Pair& pair) {
        {
            std::lock_guard<std::mutex> lock(replayMutex);
            if (replayStopping) return;
            replayQueue.push_back(CwReplayTask{session, table, pair});
        }
        replayCv.notify_one();
    }
    std::mutex mutex;
    std::map<std::string, ReaderConfig> readersByClient;
    // One dedicated AU/EMM connection per reader.  Service ECM connections
    // remain independent (v166) and never wait behind entitlement updates.
    std::map<std::string, std::shared_ptr<NewcamdAuSession>> auSessionsByClient;
    // Retained after service maps are destroyed: callbacks can still access
    // this broker while their Newcamd sessions are winding down.
    dvbstreamer5::ca::newcamd::SharedCwBroker cwBroker;
    // v166: one independent Newcamd TCP session per active service.  This
    // prevents message ids, receiver state and ECM latency from one service
    // affecting any other service that uses the same OSCam reader/account.
    std::map<std::string, std::shared_ptr<NewcamdSession>> sessionsByStream;
    std::map<std::string, std::shared_ptr<ServiceBinding>> servicesByStream;
    // Short, bounded cross-service correlation window for reader-wide failures.
    std::mutex healthMutex;
    std::map<std::string, std::deque<std::pair<uint64_t, std::string>>> healthRejects;
    std::map<std::string, uint64_t> healthLastMassLogMs;
};

constexpr size_t kMaxSessionsPerReader = 0; // 0 = unlimited
constexpr uint64_t kEmmDuplicateTtlMs = 30000;
constexpr size_t kMaxRecentEmms = 512;
constexpr size_t kMaxQueuedEmms = 64;

void write_error(char* error, size_t error_size, const std::string& message) {
    if (!error || error_size == 0) return;
    const size_t count = std::min(error_size - 1, message.size());
    std::memcpy(error, message.data(), count);
    error[count] = '\0';
}

void write_status(dvbstreamer5_ca_ts_result_v1* result, const std::string& status) {
    if (!result || status.empty()) return;
    const size_t count = std::min(sizeof(result->status) - 1, status.size());
    std::memcpy(result->status, status.data(), count);
    result->status[count] = '\0';
}

Json::Value parse_config(const char* json, std::string& error) {
    Json::Value config;
    Json::CharReaderBuilder builder;
    std::istringstream input(json && *json ? json : "{}");
    if (!Json::parseFromStream(builder, input, &config, &error)) return Json::Value();
    return config;
}

uint16_t parse_pid(const uint8_t* packet) {
    return static_cast<uint16_t>(((packet[1] & 0x1F) << 8) | packet[2]);
}

uint64_t monotonic_ms() {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count());
}

uint32_t parse_hex_value(const char* text, uint32_t maxValue) {
    if (!text || !*text) return 0;
    try {
        std::string value(text);
        if (value.rfind("0x", 0) == 0 || value.rfind("0X", 0) == 0) value.erase(0, 2);
        const unsigned long parsed = std::stoul(value, nullptr, 16);
        return parsed <= maxValue ? static_cast<uint32_t>(parsed) : 0;
    } catch (...) {
        return 0;
    }
}

bool is_irdeto_caid(uint16_t caid) {
    return ((caid & 0xFF00u) == 0x0600u) || caid == 0x1702u;
}

bool is_videoguard_caid(uint16_t caid) {
    return (caid & 0xFF00u) == 0x0900u;
}

bool is_fast_ecm_caid(uint16_t caid) {
    switch (caid) {
        case 0x09C4:
        case 0x098C:
        case 0x098D:
        case 0x09AF:
        case 0x09CD:
        case 0x0963:
            return true;
        default:
            return false;
    }
}

bool cw_is_zero(const uint8_t* cw) {
    if (!cw) return true;
    for (size_t i = 0; i < 8; ++i) {
        if (cw[i] != 0) return false;
    }
    return true;
}

bool cw_differs(const ControlWordSlot& slot, const uint8_t* cw) {
    return !slot.haveLastReceivedCw ||
        std::memcmp(slot.lastReceivedCw.data(), cw, slot.lastReceivedCw.size()) != 0;
}

void install_control_word(ControlWordSlot& slot, uint8_t ecmMode, const uint8_t* cw) {
    if (!slot.scalarKey || !slot.bsKey || !cw) return;
    if (ecmMode != 0) {
        dvbcsa_key_set_ecm(ecmMode, cw, slot.scalarKey);
        dvbcsa_bs_key_set_ecm(ecmMode, cw, slot.bsKey);
    } else {
        dvbcsa_key_set(cw, slot.scalarKey);
        dvbcsa_bs_key_set(cw, slot.bsKey);
    }
    slot.activeEcmMode = ecmMode;
    slot.valid = true;
    ++slot.updates;
}

uint8_t icam_ecm_mode(uint16_t caid, const std::vector<uint8_t>& section) {
    // OSCam-support libdvbcsa / FFdecsa iCAM patches use ECM[0x15] as the
    // CSA-ALT key-schedule selector after validating the VideoGuard short
    // header shape. Keep this byte exact; it is not a generic tail nibble.
    if (!is_videoguard_caid(caid) || section.size() <= 0x15) return 0;
    const int sectionLengthByte = static_cast<int>(section[2]);
    const int marker = static_cast<int>(section[4]);
    if (marker == 0 || (sectionLengthByte - marker) != 4) return 0;
    return section[0x15];
}

bool extract_irdeto_chid(const std::vector<uint8_t>& section, uint16_t& chid) {
    // Astra softcam/cas/irdeto.c reads CHID from ECM bytes 6..7.
    if (section.size() < 8 || (section[0] != 0x80 && section[0] != 0x81)) return false;
    chid = static_cast<uint16_t>((static_cast<uint16_t>(section[6]) << 8) | section[7]);
    return true;
}

const uint8_t* ts_payload(uint8_t* packet, size_t* payloadSize) {
    if (!packet || !payloadSize || packet[0] != 0x47) return nullptr;
    const uint8_t adaptationControl = static_cast<uint8_t>((packet[3] >> 4) & 0x03);
    if (adaptationControl == 0 || adaptationControl == 2) return nullptr;
    size_t offset = 4;
    if (adaptationControl == 3) {
        const uint8_t adaptationLength = packet[4];
        offset += 1 + adaptationLength;
        if (offset >= kTsPacketSize) return nullptr;
    }
    *payloadSize = kTsPacketSize - offset;
    return packet + offset;
}

uint8_t* ts_payload_mut(uint8_t* packet, size_t* payloadSize) {
    return const_cast<uint8_t*>(ts_payload(packet, payloadSize));
}

uint32_t descriptor_provid(const uint8_t* data, size_t size) {
    if (size >= 3) return (static_cast<uint32_t>(data[0]) << 16) |
                         (static_cast<uint32_t>(data[1]) << 8) |
                         static_cast<uint32_t>(data[2]);
    return 0;
}

void collect_ca_descriptors(const uint8_t* data, size_t size, std::set<EcmDescriptor>& out) {
    size_t pos = 0;
    while (pos + 2 <= size) {
        const uint8_t tag = data[pos];
        const uint8_t len = data[pos + 1];
        pos += 2;
        if (pos + len > size) break;
        if (tag == 0x09 && len >= 4) {
            EcmDescriptor ecm;
            ecm.caid = static_cast<uint16_t>((data[pos] << 8) | data[pos + 1]);
            ecm.pid = static_cast<uint16_t>(((data[pos + 2] & 0x1F) << 8) | data[pos + 3]);
            ecm.provid = descriptor_provid(data + pos + 4, len - 4);
            if (ecm.pid > 0 && ecm.pid < kNullPid) out.insert(ecm);
        }
        pos += len;
    }
}

void keep_reader_caid(std::set<EcmDescriptor>& descriptors, uint16_t caid) {
    if (caid == 0) return;
    for (auto it = descriptors.begin(); it != descriptors.end();) {
        if (it->caid != caid) it = descriptors.erase(it);
        else ++it;
    }
}

void parse_cat_section(const std::vector<uint8_t>& section, ServiceBinding& binding) {
    if (section.size() < 12 || section[0] != 0x01) return;
    const size_t sectionLength = static_cast<size_t>(((section[1] & 0x0F) << 8) | section[2]);
    const size_t sectionTotal = 3 + sectionLength;
    if (sectionLength < 9 || sectionTotal > section.size()) return;
    const size_t descriptorsStart = 8;
    const size_t crcStart = sectionTotal - 4;
    if (descriptorsStart > crcStart) return;

    std::set<EcmDescriptor> newEmmPids;
    collect_ca_descriptors(section.data() + descriptorsStart,
                           crcStart - descriptorsStart, newEmmPids);
    keep_reader_caid(newEmmPids, binding.defaultCaid);
    if (newEmmPids.empty()) return;

    const bool changed = newEmmPids != binding.emmPids;
    binding.emmPids = std::move(newEmmPids);
    if (changed || !binding.catRoutingAnnounced) {
        std::cerr << "NEWCAMD CAT EMM SELECT: stream_service=" << binding.serviceId
                  << " reader_caid=0x" << std::hex << binding.defaultCaid << std::dec
                  << " emm_pids=" << binding.emmPids.size()
                  << " au=astra-irdeto-filter" << std::endl;
        binding.catRoutingAnnounced = true;
    }
}

void parse_pat_section(const std::vector<uint8_t>& section, ServiceBinding& binding) {
    if (section.size() < 12 || section[0] != 0x00 || binding.serviceId == 0) return;
    const size_t sectionLength = static_cast<size_t>(((section[1] & 0x0F) << 8) | section[2]);
    const size_t sectionTotal = 3 + sectionLength;
    if (sectionLength < 9 || sectionTotal > section.size()) return;
    const size_t entriesEnd = sectionTotal - 4;
    for (size_t pos = 8; pos + 4 <= entriesEnd; pos += 4) {
        const uint16_t program = static_cast<uint16_t>((section[pos] << 8) | section[pos + 1]);
        const uint16_t pmtPid = static_cast<uint16_t>(((section[pos + 2] & 0x1F) << 8) | section[pos + 3]);
        if (program == binding.serviceId && pmtPid > 0 && pmtPid < kNullPid) {
            if (binding.pmtPid != pmtPid) {
                binding.pmtPid = pmtPid;
                binding.ecmPids.clear();
                binding.servicePayloadPids.clear();
                binding.pmtRoutingAnnounced = false;
                // Drop stale PSI assemblers except PAT and the newly selected PMT.
                auto patIt = binding.assemblers.find(0);
                SectionAssembler patCopy;
                if (patIt != binding.assemblers.end()) patCopy = patIt->second;
                binding.assemblers.clear();
                binding.assemblers.emplace(0, std::move(patCopy));
            }
            return;
        }
    }
}

void parse_pmt_section(const std::vector<uint8_t>& section, ServiceBinding& binding) {
    if (section.size() < 12 || section[0] != 0x02) return;
    const uint16_t serviceId = static_cast<uint16_t>((section[3] << 8) | section[4]);
    if (binding.serviceId && serviceId != binding.serviceId) return;

    const size_t sectionLength = static_cast<size_t>(((section[1] & 0x0F) << 8) | section[2]);
    const size_t sectionTotal = 3 + sectionLength;
    if (sectionLength < 13 || sectionTotal > section.size()) return;

    binding.serviceId = serviceId;
    std::set<EcmDescriptor> newEcmPids;
    std::set<uint16_t> newPayloadPids;

    const uint16_t pcrPid = static_cast<uint16_t>(((section[8] & 0x1F) << 8) | section[9]);
    if (pcrPid > 0 && pcrPid < kNullPid) {
        newPayloadPids.insert(pcrPid);
        if (binding.tsMonitor) binding.tsMonitor->select(pcrPid);
    }

    const uint16_t programInfoLength = static_cast<uint16_t>(((section[10] & 0x0F) << 8) | section[11]);
    size_t pos = 12;
    const size_t crcStart = sectionTotal >= 4 ? sectionTotal - 4 : sectionTotal;
    if (pos + programInfoLength > crcStart) return;
    collect_ca_descriptors(section.data() + pos, programInfoLength, newEcmPids);
    pos += programInfoLength;

    while (pos + 5 <= crcStart) {
        const uint8_t streamType = section[pos];
        const uint16_t elementaryPid = static_cast<uint16_t>(((section[pos + 1] & 0x1F) << 8) | section[pos + 2]);
        const uint16_t esInfoLength = static_cast<uint16_t>(((section[pos + 3] & 0x0F) << 8) | section[pos + 4]);
        pos += 5;
        if (pos + esInfoLength > crcStart) break;
        if (elementaryPid > 0 && elementaryPid < kNullPid) {
            newPayloadPids.insert(elementaryPid);
            if (binding.tsMonitor) binding.tsMonitor->select(elementaryPid, streamType);
        }
        collect_ca_descriptors(section.data() + pos, esInfoLength, newEcmPids);
        pos += esInfoLength;
    }

    // A PMT can advertise several CAIDs for the same service.  This reader
    // has a fixed CAID (e.g. Pervy1=0652), so do not send unrelated 0662 ECMs
    // to OSCam only to have them rejected on every rotation.
    keep_reader_caid(newEcmPids, binding.defaultCaid);
    binding.ecmPids = std::move(newEcmPids);
    binding.servicePayloadPids = std::move(newPayloadPids);
    if (!binding.pmtRoutingAnnounced) {
        std::cerr << "NEWCAMD PMT SELECT: stream_service=" << binding.serviceId
                  << " pmt_pid=" << binding.pmtPid
                  << " ecm_pids=" << binding.ecmPids.size()
                  << " payload_pids=" << binding.servicePayloadPids.size()
                  << " source=full-mpts-pat-selected" << std::endl;
        binding.pmtRoutingAnnounced = true;
    }
}

std::string ecm_signature(const std::vector<uint8_t>& section) {
    std::string key;
    key.reserve(section.size() * 2);
    static constexpr char hex[] = "0123456789abcdef";
    for (uint8_t b : section) {
        key.push_back(hex[b >> 4]);
        key.push_back(hex[b & 0x0F]);
    }
    return key;
}

EcmDescriptor descriptor_for_pid(const ServiceBinding& binding, uint16_t pid) {
    for (const auto& item : binding.ecmPids) {
        if (item.pid == pid) {
            EcmDescriptor result = item;
            if (result.caid == 0) result.caid = binding.defaultCaid;
            if (result.provid == 0) result.provid = binding.defaultProvid;
            return result;
        }
    }
    EcmDescriptor fallback;
    fallback.pid = pid;
    fallback.caid = binding.defaultCaid;
    fallback.provid = binding.defaultProvid;
    return fallback;
}

EcmDescriptor descriptor_for_emm_pid(const ServiceBinding& binding, uint16_t pid) {
    for (const auto& item : binding.emmPids) {
        if (item.pid == pid) {
            EcmDescriptor result = item;
            if (result.caid == 0) result.caid = binding.defaultCaid;
            if (result.provid == 0) result.provid = binding.defaultProvid;
            return result;
        }
    }
    EcmDescriptor fallback;
    fallback.pid = pid;
    fallback.caid = binding.defaultCaid;
    fallback.provid = binding.defaultProvid;
    return fallback;
}

dvbstreamer5::ca::newcamd::SharedCwBroker::Key broker_key(
    const std::string& reader, const EcmQueueItem& item) {
    dvbstreamer5::ca::newcamd::SharedCwBroker::Key key;
    key.reader = reader;
    key.serviceId = item.serviceId;
    key.caid = item.caid;
    key.provid = item.provid;
    key.ecmPid = item.ecmPid;
    key.ecmMode = icam_ecm_mode(item.caid, item.section);
    // A binary SHA-256 digest preserves exact ECM equality without retaining
    // another copy of the ECM payload in the broker's map key.
    uint8_t digest[SHA256_DIGEST_LENGTH]{};
    SHA256(reinterpret_cast<const unsigned char*>(item.signature.data()),
           item.signature.size(), digest);
    key.ecmSignature.assign(reinterpret_cast<const char*>(digest),
                            sizeof(digest));
    volatile uint8_t* secret = digest;
    for (size_t i = 0; i < sizeof(digest); ++i) secret[i] = 0;
    return key;
}

void pump_ecm_queue(NewcamdInstance* inst, const std::string& clientKey,
                    const std::shared_ptr<NewcamdSession>& session) {
    if (!inst || !session || !session->client || !session->connected.load()) return;

    // Hold ecmMutex across send_ecm and ownership publication. If an extremely
    // fast reply reaches the receiver thread, its callback waits here until the
    // current transaction metadata is fully installed.
    std::unique_lock<std::mutex> queueLock(session->ecmMutex);
    if (session->ecmInFlight || session->ecmQueue.empty()) return;

    EcmQueueItem item = std::move(session->ecmQueue.front());
    session->ecmQueue.pop_front();

    uint16_t messageId = 0;
    const uint64_t startedMs = monotonic_ms();
    // Keep the unchanged production path free of digest/hash work while
    // the experimental cache remains disabled.
    const bool brokerOn = sharedCwBrokerEnabled();
    using BrokerKey = dvbstreamer5::ca::newcamd::SharedCwBroker::Key;
    const BrokerKey replayKey = brokerOn ? broker_key(clientKey, item) : BrokerKey{};
    dvbstreamer5::ca::newcamd::SharedCwBroker::Pair replayPair;
    const bool replay = brokerOn && session->keyDispatch &&
        inst->cwBroker.lookup(replayKey, startedMs, replayPair);
    if (!replay && !session->client->send_ecm(
            item.serviceId, item.caid, item.provid, item.section, &messageId)) {
        session->lastError = session->client->last_error();
        std::cerr << "NEWCAMD ECM DROP: client=" << clientKey
                  << " stream=" << item.streamId
                  << " sid=" << item.serviceId
                  << " ecm_pid=" << item.ecmPid
                  << " reason=send-failed detail=" << session->lastError << std::endl;
        return;
    }

    if (replay) messageId = 0xffff; // local-only synthetic transaction id
    session->ecmInFlight = true;
    session->currentMessageId = messageId;
    session->brokerKey = replayKey;
    session->brokerReplay = replay;
    session->brokerHaveEven = false;
    session->brokerEven.fill(0);
    session->currentStreamId = item.streamId;
    session->currentEcmPid = item.ecmPid;
    session->currentStartedMs = startedMs;
    session->currentSignature = item.signature;
    session->currentEcmMode = icam_ecm_mode(item.caid, item.section);
    session->currentEcmTableId = item.section.empty() ? 0 : item.section[0];
    session->currentIsIrdeto = item.isIrdeto;
    session->currentHasIrdetoChid = item.hasIrdetoChid;
    session->currentIrdetoChid = item.irdetoChid;
    const size_t queueDepth = session->ecmQueue.size();

    if (!replay && caDiagnosticsEnabled()) {
        std::cerr << "NEWCAMD ECM SEND: client=" << clientKey
                  << " msg=" << messageId
                  << " stream=" << item.streamId
                  << " sid=" << item.serviceId
                  << " ecm_pid=" << item.ecmPid
                  << " queue_depth=" << queueDepth
                  << " queued_ms=" << (startedMs >= item.queuedMs ? startedMs - item.queuedMs : 0)
                  << " ecm_table=0x" << std::hex
                  << static_cast<unsigned>(session->currentEcmTableId) << std::dec
                  << " ecm_mode=" << static_cast<unsigned>(session->currentEcmMode);
        if (item.isIrdeto && item.hasIrdetoChid) {
            std::cerr << " irdeto_chid=0x" << std::hex << item.irdetoChid << std::dec;
        }
        std::cerr << std::endl;
    }
    if (replay) {
        // The TS thread may hold ServiceBinding::mutex at this point.
        // Post to the dedicated per-backend delivery worker instead of
        // recursively invoking the callback and deadlocking the tile.
        const uint8_t table = session->currentEcmTableId;
        inst->postReplay(session, table, replayPair);
        replayPair.wipe();
    }
}

void enqueue_ecm(NewcamdInstance* inst, const std::string& clientKey,
                 const std::shared_ptr<NewcamdSession>& session, EcmQueueItem item) {
    if (!inst || !session || !session->client || !session->connected.load()) return;

    bool shouldPump = false;
    {
        std::lock_guard<std::mutex> queueLock(session->ecmMutex);

        // Repeated transmission of the currently active ECM is normal DVB SI
        // behaviour. Do not queue the same transaction again.
        if (session->ecmInFlight && session->currentStreamId == item.streamId &&
            session->currentSignature == item.signature) {
            return;
        }

        // Keep at most one not-yet-sent ECM per service. A newly observed ECM is
        // more useful than an older queued one for that same service.
        bool replaced = false;
        for (auto& queued : session->ecmQueue) {
            if (queued.streamId == item.streamId) {
                if (queued.signature == item.signature) return;
                queued = std::move(item);
                replaced = true;
                break;
            }
        }
        if (!replaced) session->ecmQueue.push_back(std::move(item));
        shouldPump = !session->ecmInFlight;
    }
    if (shouldPump) pump_ecm_queue(inst, clientKey, session);
}

void pump_emm_queue(const std::string& clientKey,
                    const std::shared_ptr<NewcamdAuSession>& auSession) {
    if (!auSession || !auSession->connected.load() || !auSession->client) return;

    while (true) {
        EmmQueueItem item;
        uint16_t messageId = 0;
        uint64_t sentCount = 0;
        std::string sendError;
        {
            // Hold the AU mutex across send_emm and ownership publication, just
            // like the ECM scheduler.  A localhost OSCam reply can be extremely
            // fast; its callback waits until currentMessageId is installed.
            std::unique_lock<std::mutex> lock(auSession->mutex);
            if (auSession->emmInFlight || auSession->emmQueue.empty()) return;
            item = std::move(auSession->emmQueue.front());
            auSession->emmQueue.pop_front();

            if (!auSession->client->send_emm(item.serviceId, item.descriptor.caid,
                                             item.descriptor.provid, item.section,
                                             &messageId)) {
                sendError = auSession->client->last_error();
                ++auSession->emmSendErrors;
                auSession->recentEmms.erase(item.signature);
            } else {
                auSession->emmInFlight = true;
                auSession->currentMessageId = messageId;
                auSession->currentTableId = item.section.empty() ? 0 : item.section[0];
                auSession->currentSignature = item.signature;
                auSession->currentStreamId = item.streamId;
                auSession->currentStartedMs = monotonic_ms();
                sentCount = ++auSession->emmSent;
            }
        }

        if (!sendError.empty()) {
            std::cerr << "NEWCAMD EMM DROP: client=" << clientKey
                      << " stream=" << item.streamId
                      << " pid=" << item.descriptor.pid
                      << " caid=0x" << std::hex << item.descriptor.caid << std::dec
                      << " type=0x" << std::hex
                      << static_cast<unsigned>(item.section.empty() ? 0 : item.section[0])
                      << std::dec
                      << " reason=send-failed detail=" << sendError << std::endl;
            // Try the next queued update; failed signatures are no longer in the
            // dedup cache and will also be eligible on the next broadcast copy.
            continue;
        }

        if (sentCount <= 20 || (sentCount % 100) == 0 || caDiagnosticsEnabled()) {
            std::cerr << "NEWCAMD EMM SEND: client=" << clientKey
                      << " stream=" << item.streamId
                      << " sid=" << item.serviceId
                      << " msg=" << messageId
                      << " pid=" << item.descriptor.pid
                      << " caid=0x" << std::hex << item.descriptor.caid << std::dec
                      << " provid=0x" << std::hex << item.descriptor.provid << std::dec
                      << " type=0x" << std::hex
                      << static_cast<unsigned>(item.section.empty() ? 0 : item.section[0])
                      << std::dec
                      << " bytes=" << item.section.size()
                      << " total=" << sentCount
                      << " au=dedicated-reader serial=one-in-flight" << std::endl;
        }
        return;
    }
}

bool forward_irdeto_emm(const std::string& clientKey, const std::string& streamId,
                        uint16_t serviceId, const EcmDescriptor& descriptor,
                        const std::vector<uint8_t>& section,
                        const std::shared_ptr<NewcamdAuSession>& auSession) {
    if (!auSession || !auSession->connected.load() || !auSession->client) return false;
    if (!auSession->client->au_enabled() || !auSession->client->matches_irdeto_emm(section)) {
        std::lock_guard<std::mutex> lock(auSession->mutex);
        ++auSession->emmFilterDrops;
        return false;
    }

    const uint64_t now = monotonic_ms();
    const std::string signature = ecm_signature(section);
    bool shouldPump = false;
    {
        std::lock_guard<std::mutex> lock(auSession->mutex);
        for (auto it = auSession->recentEmms.begin(); it != auSession->recentEmms.end();) {
            if (now >= it->second && now - it->second >= kEmmDuplicateTtlMs)
                it = auSession->recentEmms.erase(it);
            else
                ++it;
        }
        auto duplicate = auSession->recentEmms.find(signature);
        if (duplicate != auSession->recentEmms.end() &&
            now >= duplicate->second && now - duplicate->second < kEmmDuplicateTtlMs) {
            ++auSession->emmDuplicateDrops;
            return false;
        }
        if (auSession->recentEmms.size() >= kMaxRecentEmms) {
            auSession->recentEmms.erase(auSession->recentEmms.begin());
        }
        auSession->recentEmms[signature] = now;

        if (auSession->emmQueue.size() >= kMaxQueuedEmms) {
            // Do not ever block the TS/CSA hot path on a slow card.  Drop the
            // oldest queued (not in-flight) EMM and let its next broadcast copy
            // become eligible again.
            auSession->recentEmms.erase(auSession->emmQueue.front().signature);
            auSession->emmQueue.pop_front();
            ++auSession->emmQueueDrops;
        }

        EmmQueueItem item;
        item.streamId = streamId;
        item.serviceId = serviceId;
        item.descriptor = descriptor;
        item.section = section;
        item.signature = signature;
        item.queuedMs = now;
        auSession->emmQueue.push_back(std::move(item));
        shouldPump = !auSession->emmInFlight;
    }
    if (shouldPump) pump_emm_queue(clientKey, auSession);
    return true;
}

// Diagnostic-only correlation: three distinct service failures within eight
// seconds point to a shared upstream reader outage rather than one bad ECM.
// Never retain CW, ECM bytes, signatures, passwords or reader configuration.
void report_ca_health_reject(NewcamdInstance* inst,
                             const std::string& clientKey,
                             const std::string& streamId) {
    if (!inst) return;
    const uint64_t now = monotonic_ms();
    size_t affected = 0;
    bool report = false;
    {
        std::lock_guard<std::mutex> lock(inst->healthMutex);
        auto& recent = inst->healthRejects[clientKey];
        while (!recent.empty() &&
               (now < recent.front().first || now - recent.front().first > 8000))
            recent.pop_front();
        recent.emplace_back(now, streamId);
        if (recent.size() > 128) recent.pop_front();
        std::set<std::string> streams;
        for (const auto& item : recent) streams.insert(item.second);
        affected = streams.size();
        auto& last = inst->healthLastMassLogMs[clientKey];
        if (affected >= 3 && (last == 0 || now < last || now - last >= 30000)) {
            last = now;
            report = true;
        }
    }
    if (report) {
        std::cerr << "CA HEALTH WARNING: event=multi_service_no_cw"
                  << " client=" << clientKey
                  << " affected_services=" << affected
                  << " window_ms=8000" << std::endl;
    }
}

void configure_service_callback(NewcamdInstance* inst,
                                const std::string& clientKey,
                                const std::string& streamId,
                                const std::shared_ptr<ServiceBinding>& binding,
                                const std::shared_ptr<NewcamdSession>& session) {
    if (!session || !session->client) return;
    auto callback =
        [inst, clientKey, streamId,
         weakBinding = std::weak_ptr<ServiceBinding>(binding),
         weakSession = std::weak_ptr<NewcamdSession>(session)]
        (uint16_t messageId, uint8_t responseCommand, uint8_t parity, const uint8_t* cw) {
        if (!inst || messageId == 0) return;
        auto session = weakSession.lock();
        if (!session) return;

        uint16_t expectedMessageId = 0;
        uint64_t startedMs = 0;
        uint8_t currentEcmMode = 0;
        uint8_t currentEcmTableId = 0;
        bool currentIsIrdeto = false;
        bool currentHasIrdetoChid = false;
        uint16_t currentIrdetoChid = 0;
        std::string currentSignature;
        {
            std::lock_guard<std::mutex> queueLock(session->ecmMutex);
            if (!session->ecmInFlight) {
                std::cerr << "NEWCAMD CW DROP: client=" << clientKey
                          << " stream=" << streamId
                          << " msg=" << messageId
                          << " reason=no-inflight-ecm" << std::endl;
                return;
            }
            expectedMessageId = session->currentMessageId;
            startedMs = session->currentStartedMs;
            currentIsIrdeto = session->currentIsIrdeto;
            currentHasIrdetoChid = session->currentHasIrdetoChid;
            currentIrdetoChid = session->currentIrdetoChid;
            currentSignature = session->currentSignature;
            currentEcmMode = session->currentEcmMode;
            currentEcmTableId = session->currentEcmTableId;
        }

        if (messageId != expectedMessageId) {
            std::cerr << "NEWCAMD CW DROP: client=" << clientKey
                      << " stream=" << streamId
                      << " msg=" << messageId
                      << " expected_msg=" << expectedMessageId
                      << " reason=transaction-mismatch" << std::endl;
            return;
        }

        // NewcamdClient uses parity=0xFF with cw=nullptr for a valid ECM reply
        // that did not contain a CW (OSCam 'not found').  v175 left the session
        // permanently ecmInFlight in this case, so the first unsubscribed Irdeto
        // CHID blocked all later ECMs.  Complete the transaction and allow the
        // next CHID/ECM to be tried.
        if (!cw || parity == 0xFF) {
            {
                std::lock_guard<std::mutex> queueLock(session->ecmMutex);
                if (session->ecmInFlight && session->currentMessageId == messageId) {
                    session->ecmInFlight = false;
                    session->currentMessageId = 0;
                    session->currentStreamId.clear();
                    session->currentEcmPid = 0;
                    session->currentStartedMs = 0;
                    session->currentSignature.clear();
                    session->currentEcmMode = 0;
                    session->currentEcmTableId = 0;
                    session->currentIsIrdeto = false;
                    session->currentHasIrdetoChid = false;
                    session->currentIrdetoChid = 0;
                    session->brokerHaveEven = false;
                    session->brokerEven.fill(0);
                    session->brokerKey = {};
                    session->brokerReplay = false;
                }
            }

            auto target = weakBinding.lock();
            if (target && currentIsIrdeto && currentHasIrdetoChid) {
                std::lock_guard<std::mutex> serviceLock(target->mutex);
                const uint64_t now = monotonic_ms();
                target->rejectedIrdetoChidUntilMs[currentIrdetoChid] = now + 15000;
                if (target->tsMonitor)
                    target->tsMonitor->onEcmResult(false, now >= startedMs ? now - startedMs : 0);
                if (target->irdetoChidSelected && target->selectedIrdetoChid == currentIrdetoChid) {
                    target->irdetoChidSelected = false;
                }
                std::cerr << "NEWCAMD IRDETO CHID REJECT: client=" << clientKey
                          << " stream=" << streamId
                          << " sid=" << target->serviceId
                          << " chid=0x" << std::hex << currentIrdetoChid << std::dec
                          << " retry_after_ms=15000" << std::endl;
            } else {
                std::cerr << "NEWCAMD ECM REJECT: client=" << clientKey
                          << " stream=" << streamId
                          << " msg=" << messageId
                          << " reason=no-control-word" << std::endl;
            }
            if (auto healthTarget = weakBinding.lock()) {
                std::lock_guard<std::mutex> healthLock(healthTarget->mutex);
                ++healthTarget->healthNoCwReplies;
            }
            report_ca_health_reject(inst, clientKey, streamId);
            pump_ecm_queue(inst, clientKey, session);
            return;
        }

        auto target = weakBinding.lock();
        if (!target) {
            std::cerr << "NEWCAMD CW DROP: client=" << clientKey
                      << " stream=" << streamId
                      << " msg=" << messageId
                      << " parity=" << ((parity & 1) ? "ODD" : "EVEN")
                      << " reason=stream-gone" << std::endl;
        } else {
            uint16_t sid = 0;
            bool newlySelectedChid = false;
            {
                std::lock_guard<std::mutex> serviceLock(target->mutex);
                const bool fastEcm =
                    currentEcmMode != 0 && is_fast_ecm_caid(target->defaultCaid);
                const bool ordinaryVideoGuard = !fastEcm &&
                    is_videoguard_caid(target->defaultCaid);
                const bool irdetoBuffer = !fastEcm &&
                    is_irdeto_caid(target->defaultCaid) && irdetoCwBufferEnabled();
                const uint8_t expectedParity =
                    currentEcmTableId == 0x81 ? 1U : 0U;
                const bool responseMatchesEcm =
                    currentEcmTableId == 0 ||
                    responseCommand == currentEcmTableId;
                const bool parityMatchesEcm =
                    !fastEcm || (parity & 1U) == expectedParity;

                ControlWordSlot& slot = (parity & 1) ? target->odd : target->even;
                if (!slot.scalarKey || !slot.bsKey) return;

                const uint8_t tscParity = (parity & 1) ? 3U : 2U;
                const bool zeroCw = cw_is_zero(cw);
                const bool changedCw = !zeroCw && (cw_differs(slot, cw) ||
                    (fastEcm && slot.lastReceivedEcmMode != currentEcmMode));
                const auto irdetoDecision =
                    dvbstreamer5::ca::newcamd::IrdetoCwBufferPolicy::decide(
                        zeroCw, changedCw, slot.valid,
                        target->irdetoObservedTsc, tscParity);
                using IrdetoDecision =
                    dvbstreamer5::ca::newcamd::IrdetoCwBufferPolicy::Decision;

                bool installed = false;
                bool staged = false;
                bool acceptedCw = false;
                const char* fastAction = "install";

                if (fastEcm && !responseMatchesEcm) {
                    fastAction = "ignore-response-table";
                } else if (fastEcm && !parityMatchesEcm) {
                    ++target->fastEcmIgnoredHalves;
                    fastAction = "ignore-nonmatching-half";
                } else if (fastEcm && zeroCw) {
                    ++target->fastEcmZeroCwSkips;
                    fastAction = "skip-zero";
                } else if (fastEcm && !changedCw) {
                    ++target->fastEcmUnchangedCwSkips;
                    acceptedCw = true;
                    fastAction = "skip-unchanged";
                } else if (irdetoBuffer &&
                           irdetoDecision == IrdetoDecision::SkipZero) {
                    // An empty Newcamd half must not erase a valid Irdeto key.
                    ++target->irdetoZeroSkips;
                    fastAction = "skip-zero";
                } else if (irdetoBuffer &&
                           irdetoDecision == IrdetoDecision::SkipUnchanged) {
                    ++target->irdetoSameCwSkips;
                    acceptedCw = true;
                    fastAction = "skip-unchanged";
                } else {
                    if (fastEcm) {
                        std::memcpy(
                            slot.lastReceivedCw.data(), cw, slot.lastReceivedCw.size());
                        slot.haveLastReceivedCw = true;
                        slot.lastReceivedEcmMode = currentEcmMode;
                        acceptedCw = true;

                        // Sky FastECM can deliver the next CW before the transport
                        // changes TSC parity. Replacing the key for the parity that
                        // is still on-air corrupts every packet until that change.
                        // Preserve the current key and arm the new one for the next
                        // entry into the same parity.
                        if (slot.valid && target->fastEcmObservedParity == tscParity) {
                            std::memcpy(
                                slot.pendingCw.data(), cw, slot.pendingCw.size());
                            slot.pendingEcmMode = currentEcmMode;
                            slot.pendingValid = true;
                            staged = true;
                            ++target->fastEcmStages;
                            fastAction = "stage";
                        } else {
                            dvbstreamer5::ca::newcamd::installSupersedingCw(
                                slot, currentEcmMode, cw,
                                [&](uint8_t mode, const uint8_t* bytes) {
                                    install_control_word(slot, mode, bytes);
                                });
                            installed = true;
                        }
                    } else if (irdetoBuffer) {
                        // Keep the CW currently decrypting this TSC parity.
                        // Stage the incoming CW until TS leaves this parity
                        // and returns. The other parity can be updated now.
                        std::memcpy(slot.lastReceivedCw.data(), cw, slot.lastReceivedCw.size());
                        slot.haveLastReceivedCw = true;
                        acceptedCw = true;
                        if (irdetoDecision == IrdetoDecision::Stage) {
                            std::memcpy(slot.pendingCw.data(), cw, slot.pendingCw.size());
                            slot.pendingEcmMode = currentEcmMode;
                            slot.pendingValid = true;
                            ++target->irdetoCwStages;
                            staged = true;
                            fastAction = "stage";
                        } else {
                            slot.pendingValid = false;
                            slot.pendingEcmMode = 0;
                            slot.pendingCw.fill(0);
                            install_control_word(slot, currentEcmMode, cw);
                            installed = true;
                        }
                    } else if (ordinaryVideoGuard) {
                        installed = dvbstreamer5::ca::newcamd::applyNonemptyReply(
                            zeroCw, [&] {
                                dvbstreamer5::ca::newcamd::installSupersedingCw(
                                    slot, currentEcmMode, cw,
                                    [&](uint8_t mode, const uint8_t* bytes) {
                                        install_control_word(slot, mode, bytes);
                                    });
                                std::memcpy(slot.lastReceivedCw.data(), cw,
                                            slot.lastReceivedCw.size());
                                slot.haveLastReceivedCw = true;
                                slot.lastReceivedEcmMode = currentEcmMode;
                            });
                        acceptedCw = installed;
                        if (!installed) {
                            fastAction = "skip-zero";
                            const auto n = ++target->ordinaryVideoGuardZeroSkips;
                            if (n <= 3 || (n & (n - 1)) == 0) {
                                std::cerr << "NEWCAMD ZERO HALF IGNORED: stream=" << streamId
                                          << " sid=" << target->serviceId
                                          << " parity=" << ((parity & 1U) ? "ODD" : "EVEN")
                                          << " occurrences=" << n << std::endl;
                            }
                        }
                    } else {
                        install_control_word(slot, currentEcmMode, cw);
                        installed = true;
                        acceptedCw = !zeroCw;
                    }

                    if (installed) ++target->cwUpdates;
                }

                if (irdetoBuffer && (caDiagnosticsEnabled() || staged ||
                                     zeroCw)) {
                    const uint64_t responseMs = monotonic_ms();
                    std::cerr << "NEWCAMD IRDETO CW BUFFER: stream=" << streamId
                              << " sid=" << target->serviceId
                              << " parity=" << ((parity & 1) ? "ODD" : "EVEN")
                              << " observed_tsc="
                              << static_cast<unsigned>(target->irdetoObservedTsc)
                              << " action=" << fastAction
                              << " latency_ms="
                              << (responseMs >= startedMs ? responseMs - startedMs : 0)
                              << std::endl;
                }

                if (currentEcmMode != 0 && !target->icamModeLogged) {
                    target->icamModeLogged = true;
                    std::cerr << "NEWCAMD ICAM MODE: stream=" << streamId
                              << " sid=" << target->serviceId
                              << " caid=0x" << std::hex << target->defaultCaid << std::dec
                              << " ecm_mode=" << static_cast<unsigned>(currentEcmMode)
                              << std::endl;
                }
                // V424: routine FastECM decisions are extremely frequent across
                // 7-10 concurrent iCAM services. Synchronous stderr/journald
                // writes under this service mutex used to delay TS processing.
                // Retain exact diagnostics only with explicit CA_DIAGNOSTICS.
                if (fastEcm && caDiagnosticsEnabled()) {
                    std::cerr << "NEWCAMD FASTECM CW: stream=" << streamId
                              << " sid=" << target->serviceId
                              << " parity=" << ((parity & 1) ? "ODD" : "EVEN")
                              << " ecm_table=0x" << std::hex
                              << static_cast<unsigned>(currentEcmTableId) << std::dec
                              << " response_table=0x" << std::hex
                              << static_cast<unsigned>(responseCommand) << std::dec
                              << " observed_tsc="
                              << static_cast<unsigned>(target->fastEcmObservedParity)
                              << " action=" << fastAction
                              << std::endl;
                }
                if ((parity & 1U) != 0U) {
                    ++target->healthCwReplies;
                    target->healthLastCwMs = monotonic_ms();
                    const uint64_t latency = target->healthLastCwMs >= startedMs
                        ? target->healthLastCwMs - startedMs : 0;
                    if (latency >= 1000) {
                        std::cerr << "CA HEALTH WARNING: event=slow_ecm"
                                  << " client=" << clientKey
                                  << " stream=" << streamId
                                  << " sid=" << target->serviceId
                                  << " latency_ms=" << latency << std::endl;
                    }
                }
                sid = target->serviceId;
                if (target->tsMonitor && (parity & 1U) && acceptedCw) {
                    const uint64_t completedMs = monotonic_ms();
                    const uint64_t latency = completedMs >= startedMs
                        ? completedMs - startedMs : 0;
                    target->tsMonitor->onEcmResult(true, latency);
                    std::cerr << "CA V238 CW EVENT: stream=" << streamId
                              << " sid=" << sid
                              << " parity=ODD"
                              << " chid=0x" << std::hex << currentIrdetoChid << std::dec
                              << " latency_ms=" << latency
                              << " cw_action=" << fastAction << std::endl;
                }
                if (((!fastEcm && !irdetoBuffer && !ordinaryVideoGuard && (parity & 1)) ||
                     (ordinaryVideoGuard && acceptedCw) ||
                     ((!fastEcm && irdetoBuffer) && (parity & 1) && acceptedCw) ||
                     (fastEcm && acceptedCw)) && !currentSignature.empty()) {
                    target->lastSuccessfulEcmSignature = currentSignature;
                }

                if (currentIsIrdeto && currentHasIrdetoChid && !target->irdetoChidSelected) {
                    target->irdetoChidSelected = true;
                    target->selectedIrdetoChid = currentIrdetoChid;
                    target->rejectedIrdetoChidUntilMs.clear();
                    newlySelectedChid = true;
                }
            }
            // Keep an exact, short-lived CW pair for another *identical*
            // authorized ECM request on this reader. Capture both halves of
            // the same server transaction and never share partial/zero CWs.
            if (sharedCwBrokerEnabled() && cw &&
                responseCommand == currentEcmTableId &&
                (parity == 0 || parity == 1)) {
                dvbstreamer5::ca::newcamd::SharedCwBroker::Pair pair;
                dvbstreamer5::ca::newcamd::SharedCwBroker::Key key;
                bool publish = false;
                {
                    std::lock_guard<std::mutex> queueLock(session->ecmMutex);
                    if (session->ecmInFlight &&
                        session->currentMessageId == messageId &&
                        !session->brokerReplay) {
                        if (parity == 0 && !cw_is_zero(cw)) {
                            std::memcpy(session->brokerEven.data(), cw, 8);
                            session->brokerHaveEven = true;
                        } else if (parity == 1) {
                            if (session->brokerHaveEven && !cw_is_zero(cw)) {
                                pair.even = session->brokerEven;
                                std::memcpy(pair.odd.data(), cw, 8);
                                key = session->brokerKey;
                                publish = true;
                            }
                            session->brokerEven.fill(0);
                            session->brokerHaveEven = false;
                        }
                    }
                }
                if (publish) inst->cwBroker.publish(key, monotonic_ms(), pair);
                pair.wipe();
            }
            const uint64_t now = monotonic_ms();
            if (newlySelectedChid) {
                std::cerr << "NEWCAMD IRDETO CHID SELECT: client=" << clientKey
                          << " stream=" << streamId
                          << " sid=" << sid
                          << " chid=0x" << std::hex << currentIrdetoChid << std::dec
                          << std::endl;
            }
            if (caDiagnosticsEnabled()) {
                std::cerr << "NEWCAMD CW MAP: client=" << clientKey
                          << " session=per-service"
                          << " stream=" << streamId
                          << " msg=" << messageId
                          << " sid=" << sid
                          << " parity=" << ((parity & 1) ? "ODD" : "EVEN")
                          << " ecm_mode=" << static_cast<unsigned>(currentEcmMode)
                          << " latency_ms=" << (now >= startedMs ? now - startedMs : 0)
                          << std::endl;
            }
        }

        // NewcamdClient emits EVEN then ODD for the same successful response.
        // ODD completes the service-local transaction and allows the next ECM.
        if (parity & 1) {
            {
                std::lock_guard<std::mutex> queueLock(session->ecmMutex);
                if (session->ecmInFlight && session->currentMessageId == messageId) {
                    session->ecmInFlight = false;
                    session->currentMessageId = 0;
                    session->currentStreamId.clear();
                    session->currentEcmPid = 0;
                    session->currentStartedMs = 0;
                    session->currentSignature.clear();
                    session->currentEcmMode = 0;
                    session->currentEcmTableId = 0;
                    session->currentIsIrdeto = false;
                    session->currentHasIrdetoChid = false;
                    session->currentIrdetoChid = 0;
                    session->brokerHaveEven = false;
                    session->brokerEven.fill(0);
                    session->brokerKey = {};
                    session->brokerReplay = false;
                }
            }
            pump_ecm_queue(inst, clientKey, session);
        }
    };
    session->keyDispatch = callback;
    session->client->set_key_update_callback(std::move(callback));
}

} // namespace

extern "C" {

static void* newcamd_create(const struct dvbstreamer5_ca_host_api_v1* host) {
    (void)host;
    return new NewcamdInstance();
}

static void newcamd_destroy(void* instance) {
    delete static_cast<NewcamdInstance*>(instance);
}

static int newcamd_open_reader(void* instance, const struct dvbstreamer5_ca_reader_info_v1* reader, char* error, size_t error_size) {
    auto* inst = static_cast<NewcamdInstance*>(instance);
    if (!inst || !reader || !reader->reader_key || !*reader->reader_key) {
        write_error(error, error_size, "invalid Newcamd CAM client instance");
        return DVBSTREAMER5_CA_RESULT_ERROR;
    }

    const std::string clientKey = reader->reader_key;
    std::string parseError;
    Json::Value config = parse_config(reader->backend_config_json, parseError);
    if (!parseError.empty()) {
        write_error(error, error_size, "invalid Newcamd backend_config JSON: " + parseError);
        return DVBSTREAMER5_CA_RESULT_ERROR;
    }

    ReaderConfig readerConfig;
    readerConfig.host = config.get("host", "127.0.0.1").asString();
    readerConfig.port = config.get("port", 15000).asInt();
    readerConfig.user = config.get("user", "user").asString();
    readerConfig.pass = config.get("pass", "pass").asString();
    readerConfig.des = config.get("des", "0102030405060708091011121314").asString();
    readerConfig.caid = static_cast<uint16_t>(parse_hex_value(reader->caid, 0xFFFFu));
    readerConfig.provid = parse_hex_value(reader->provider, 0xFFFFFFu);

    // v196: keep the reader probe alive as a dedicated AU/EMM Newcamd
    // connection.  Astra forwards addressed Irdeto EMMs over its CAM session;
    // the old DVBStreamer5 probe disconnected immediately and therefore the
    // card never received entitlement updates while our service sessions ran.
    auto auSession = std::make_shared<NewcamdAuSession>();
    auSession->client = std::make_unique<NewcamdClient>(
        readerConfig.host, readerConfig.port, readerConfig.user,
        readerConfig.pass, readerConfig.des);
    if (!auSession->client->connect() || !auSession->client->login()) {
        const std::string detail = auSession->client->last_error();
        write_error(error, error_size,
                    detail.empty() ? "Newcamd connect/login failed"
                                   : "Newcamd connect/login failed: " + detail);
        return DVBSTREAMER5_CA_RESULT_ERROR;
    }

    const uint16_t cardCaid = auSession->client->card_caid();
    if (cardCaid != 0) readerConfig.caid = cardCaid;
    auSession->client->set_emm_ack_callback(
        [clientKey, weakAu = std::weak_ptr<NewcamdAuSession>(auSession)]
        (uint16_t messageId, uint8_t tableId) {
            auto au = weakAu.lock();
            if (!au) return;

            uint64_t acked = 0;
            uint64_t latencyMs = 0;
            std::string streamId;
            bool matched = false;
            {
                std::lock_guard<std::mutex> lock(au->mutex);
                if (au->emmInFlight && au->currentMessageId == messageId) {
                    const uint64_t now = monotonic_ms();
                    latencyMs = now >= au->currentStartedMs ? now - au->currentStartedMs : 0;
                    streamId = au->currentStreamId;
                    au->emmInFlight = false;
                    au->currentMessageId = 0;
                    au->currentTableId = 0;
                    au->currentSignature.clear();
                    au->currentStreamId.clear();
                    au->currentStartedMs = 0;
                    acked = ++au->emmAcked;
                    matched = true;
                }
            }
            if (!matched) {
                std::cerr << "NEWCAMD EMM ACK DROP: client=" << clientKey
                          << " msg=" << messageId
                          << " type=0x" << std::hex << static_cast<unsigned>(tableId) << std::dec
                          << " reason=transaction-mismatch" << std::endl;
                return;
            }
            if (acked <= 20 || (acked % 100) == 0 || caDiagnosticsEnabled()) {
                std::cerr << "NEWCAMD EMM ACK: client=" << clientKey
                          << " stream=" << streamId
                          << " msg=" << messageId
                          << " type=0x" << std::hex << static_cast<unsigned>(tableId) << std::dec
                          << " latency_ms=" << latencyMs
                          << " total=" << acked << std::endl;
            }
            pump_emm_queue(clientKey, au);
        });
    auSession->client->start_receiver();
    auSession->connected = true;

    std::shared_ptr<NewcamdAuSession> replacedAuSession;
    {
        std::lock_guard<std::mutex> lock(inst->mutex);
        auto old = inst->auSessionsByClient.find(clientKey);
        if (old != inst->auSessionsByClient.end()) replacedAuSession = old->second;
        inst->readersByClient[clientKey] = readerConfig;
        inst->auSessionsByClient[clientKey] = auSession;
    }
    replacedAuSession.reset();

    std::cerr << "NEWCAMD READER READY: client=" << clientKey
              << " session_mode=per-service max_sessions=unlimited"
              << " reader_caid=0x" << std::hex << readerConfig.caid << std::dec
              << std::endl;
    std::cerr << "NEWCAMD AU SESSION: client=" << clientKey
              << " mode=dedicated-reader-tcp"
              << " au=" << (auSession->client->au_enabled() ? "enabled" : "disabled")
              << " card_caid=0x" << std::hex << auSession->client->card_caid() << std::dec
              << " providers=" << auSession->client->providers().size()
              << " emm_filter=astra-irdeto-address"
              << " emm_dedup_ttl_ms=" << kEmmDuplicateTtlMs
              << std::endl;
    if (!auSession->client->au_enabled()) {
        std::cerr << "NEWCAMD AU WARNING: client=" << clientKey
                  << " server reported AU disabled; ECM decoding remains available but EMM will not be sent"
                  << std::endl;
    }
    return DVBSTREAMER5_CA_RESULT_OK;
}

static void newcamd_close_reader(void* instance, const char* reader_key) {
    auto* inst = static_cast<NewcamdInstance*>(instance);
    if (!inst || !reader_key) return;

    const std::string clientKey = reader_key;
    std::vector<std::shared_ptr<NewcamdSession>> removedSessions;
    std::shared_ptr<NewcamdAuSession> removedAuSession;
    {
        std::lock_guard<std::mutex> lock(inst->mutex);
        for (auto it = inst->servicesByStream.begin(); it != inst->servicesByStream.end();) {
            if (it->second && it->second->clientKey == clientKey) {
                auto sit = inst->sessionsByStream.find(it->first);
                if (sit != inst->sessionsByStream.end()) {
                    removedSessions.push_back(sit->second);
                    inst->sessionsByStream.erase(sit);
                }
                it = inst->servicesByStream.erase(it);
            } else {
                ++it;
            }
        }
        auto auIt = inst->auSessionsByClient.find(clientKey);
        if (auIt != inst->auSessionsByClient.end()) {
            removedAuSession = auIt->second;
            inst->auSessionsByClient.erase(auIt);
        }
        inst->readersByClient.erase(clientKey);
    }
    removedSessions.clear();
    removedAuSession.reset();
    inst->cwBroker.invalidateReader(clientKey);
}

static int newcamd_start_service(void* instance, const char* reader_key,
                                 const struct dvbstreamer5_ca_service_info_v1* service,
                                 char* error, size_t error_size) {
    auto* inst = static_cast<NewcamdInstance*>(instance);
    if (!inst || !reader_key || !service || !service->stream_id) {
        write_error(error, error_size, "invalid Newcamd service binding");
        return DVBSTREAMER5_CA_RESULT_ERROR;
    }

    const std::string clientKey = reader_key;
    const std::string streamId = service->stream_id;
    ReaderConfig config;
    size_t activeForReader = 0;
    {
        std::lock_guard<std::mutex> lock(inst->mutex);
        auto readerIt = inst->readersByClient.find(clientKey);
        if (readerIt == inst->readersByClient.end()) {
            write_error(error, error_size, "Newcamd CAM reader is not configured");
            return DVBSTREAMER5_CA_RESULT_ERROR;
        }
        config = readerIt->second;
        if (inst->sessionsByStream.count(streamId)) return DVBSTREAMER5_CA_RESULT_OK;
        for (const auto& entry : inst->servicesByStream) {
            if (entry.second && entry.second->clientKey == clientKey) ++activeForReader;
        }
        if (kMaxSessionsPerReader != 0 && activeForReader >= kMaxSessionsPerReader) {
            write_error(error, error_size, "Newcamd per-reader service session limit reached");
            return DVBSTREAMER5_CA_RESULT_ERROR;
        }
    }

    auto binding = std::make_shared<ServiceBinding>();
    binding->clientKey = clientKey;
    binding->serviceId = service->service_id <= 0xFFFF
        ? static_cast<uint16_t>(service->service_id) : 0;
    binding->defaultCaid = config.caid;
    binding->defaultProvid = config.provid;
    if (tsIntegrityMonitorEnabled()) {
        binding->tsMonitor =
            std::make_unique<dvbstreamer5::ca::newcamd::TsIntegrityMonitor>();
    }

    auto session = std::make_shared<NewcamdSession>();
    session->client = std::make_unique<NewcamdClient>(
        config.host, config.port, config.user, config.pass, config.des);
    configure_service_callback(inst, clientKey, streamId, binding, session);

    if (!session->client->connect() || !session->client->login()) {
        const std::string detail = session->client->last_error();
        write_error(error, error_size,
                    detail.empty() ? "Newcamd service session connect/login failed"
                                   : "Newcamd service session connect/login failed: " + detail);
        return DVBSTREAMER5_CA_RESULT_ERROR;
    }
    session->client->start_receiver();
    session->connected = true;
    session->lastError = session->client->last_error();

    {
        std::lock_guard<std::mutex> lock(inst->mutex);
        // Recheck the limit under the commit lock in case two services started
        // at the same time.
        activeForReader = 0;
        for (const auto& entry : inst->servicesByStream) {
            if (entry.second && entry.second->clientKey == clientKey) ++activeForReader;
        }
        if (kMaxSessionsPerReader != 0 && activeForReader >= kMaxSessionsPerReader) {
            session->connected = false;
            session.reset();
            write_error(error, error_size, "Newcamd per-reader service session limit reached");
            return DVBSTREAMER5_CA_RESULT_ERROR;
        }
        inst->servicesByStream[streamId] = binding;
        inst->sessionsByStream[streamId] = session;
    }

    std::cerr << "NEWCAMD SERVICE SESSION: client=" << clientKey
              << " stream=" << streamId
              << " sid=" << binding->serviceId
              << " caid=0x" << std::hex << binding->defaultCaid << std::dec
              << " mode=independent-tcp session=" << (activeForReader + 1)
              << " max_sessions=unlimited"
              << " csa=native-bitslice-chunked"
              << " bs_batch_size=" << dvbcsa_bs_batch_size()
              << " full_native_batch=on"
              << " ecm_duplicate_suppression=on"
              << " ca_diagnostics=" << (caDiagnosticsEnabled() ? "on" : "off")
              << " ca_ts_monitor=" << (binding->tsMonitor ? "on" : "off")
              << std::endl;
    return DVBSTREAMER5_CA_RESULT_OK;
}

static void newcamd_stop_service(void* instance, const char* stream_id) {
    auto* inst = static_cast<NewcamdInstance*>(instance);
    if (!inst || !stream_id) return;
    const std::string streamId = stream_id;
    std::shared_ptr<NewcamdSession> removedSession;
    {
        std::lock_guard<std::mutex> lock(inst->mutex);
        inst->servicesByStream.erase(streamId);
        auto sit = inst->sessionsByStream.find(streamId);
        if (sit != inst->sessionsByStream.end()) {
            removedSession = sit->second;
            inst->sessionsByStream.erase(sit);
        }
    }
    removedSession.reset();
}

static void decrypt_csa_batch_chunk(ControlWordSlot& slot,
                                    std::vector<struct dvbcsa_bs_batch_s>& batch,
                                    size_t& count,
                                    bool fullNativeChunk,
                                    ServiceBinding& binding,
                                    bool diagnostics) {
    if (!slot.valid || !slot.scalarKey || !slot.bsKey || count == 0) return;

    const size_t nativeBatch = batch.empty() ? 0 : (batch.size() - 1);
    if (nativeBatch == 0) return;
    const size_t bitsliceThreshold = std::min<size_t>(nativeBatch, 8);

    // dvbcsa_bs_decrypt() expects a null sentinel after the last valid lane.
    // DvbcsaBatchScratch reserves nativeBatch+1 entries specifically for it.
    batch[count].data = nullptr;
    batch[count].len = 0;

    // The upstream OSCam/libdvbcsa iCAM integration uses the bitslice API
    // even for a single packet.  Keep ordinary CSA's small-tail scalar fast
    // path, but never send ECM-aware (CSA-ALT/iCAM) packets through our custom
    // scalar key wrapper.  This gives iCAM the exact decrypt path validated by
    // OSCam's StreamRelay and the official dvbcsa_bs_key_set_ecm() patch.
    const bool forceBitsliceForIcam = slot.activeEcmMode != 0;
    if (forceBitsliceForIcam || count >= bitsliceThreshold) {
        dvbcsa_bs_decrypt(
            slot.bsKey, batch.data(), static_cast<unsigned int>(kTsPacketSize - 4));
        if (diagnostics) {
            if (forceBitsliceForIcam && count < bitsliceThreshold)
                ++binding.diagIcamForcedBitsliceChunks;
            if (fullNativeChunk && count == nativeBatch) ++binding.diagBsFullChunks;
            else ++binding.diagBsTailChunks;
        }
    } else {
        for (size_t i = 0; i < count; ++i) {
            if (batch[i].data && batch[i].len) {
                dvbcsa_decrypt(slot.scalarKey, batch[i].data, batch[i].len);
                if (diagnostics) ++binding.diagScalarTailPackets;
            }
        }
    }
    count = 0;
}

static bool has_pes_start_code(const uint8_t* payload, size_t size) {
    return payload && size >= 3 && payload[0] == 0x00 &&
           payload[1] == 0x00 && payload[2] == 0x01;
}

static void verify_csa_probe(ServiceBinding& binding, const CsaVerifyProbe& probe) {
    if (!probe.decryptedPayload || probe.payloadSize < 3) return;

    ++binding.diagPusiChecked;
    binding.diagVerifySamplePid = probe.pid;
    if (has_pes_start_code(probe.decryptedPayload, probe.payloadSize)) {
        ++binding.diagPesOk;
        return;
    }

    ++binding.diagPesBad;

    // A failed normal decode is tested against the opposite CW parity on a
    // private copy of the original encrypted payload.  This is diagnostic-only:
    // the alternate result never reaches the transport stream.
    ControlWordSlot& swappedSlot =
        probe.scramblingControl == 3 ? binding.even : binding.odd;
    if (!swappedSlot.valid || !swappedSlot.scalarKey) return;

    auto swappedPayload = probe.encryptedPayload;
    dvbcsa_decrypt(swappedSlot.scalarKey, swappedPayload.data(), probe.payloadSize);
    if (!has_pes_start_code(swappedPayload.data(), probe.payloadSize)) return;

    ++binding.diagParitySwapPesOk;
    if (probe.scramblingControl == 3)
        ++binding.diagParitySwapOddToEven;
    else
        ++binding.diagParitySwapEvenToOdd;
}

static int newcamd_process_ts(void* instance, const char* stream_id, uint8_t* data, size_t size, struct dvbstreamer5_ca_ts_result_v1* result) {
    if (!instance || !stream_id || !data || !result) return DVBSTREAMER5_CA_RESULT_PASSTHROUGH;
    auto* inst = static_cast<NewcamdInstance*>(instance);
    std::shared_ptr<ServiceBinding> bindingPtr;
    std::shared_ptr<NewcamdSession> session;
    std::shared_ptr<NewcamdAuSession> auSession;
    {
        // Resolve stable shared objects under the global lock, then release it.
        // Each service has its own lock so multiple channels can descramble and
        // submit ECMs concurrently without blocking CW delivery to other streams.
        std::lock_guard<std::mutex> instanceLock(inst->mutex);
        auto serviceIt = inst->servicesByStream.find(stream_id);
        if (serviceIt == inst->servicesByStream.end() || !serviceIt->second) return DVBSTREAMER5_CA_RESULT_PASSTHROUGH;
        bindingPtr = serviceIt->second;
        auto sessionIt = inst->sessionsByStream.find(stream_id);
        if (sessionIt == inst->sessionsByStream.end() || !sessionIt->second) return DVBSTREAMER5_CA_RESULT_PASSTHROUGH;
        session = sessionIt->second;
        auto auIt = inst->auSessionsByClient.find(bindingPtr->clientKey);
        if (auIt != inst->auSessionsByClient.end()) auSession = auIt->second;
    }
    if (!session->connected.load() || !session->client) return DVBSTREAMER5_CA_RESULT_PASSTHROUGH;
    std::lock_guard<std::mutex> serviceLock(bindingPtr->mutex);
    ServiceBinding& binding = *bindingPtr;

    bool changed = false;
    bool waitingForKey = false;
    bool sawEcm = false;
    const bool diagnostics = caDiagnosticsEnabled();
    const bool irdetoBuffer =
        is_irdeto_caid(binding.defaultCaid) && irdetoCwBufferEnabled();
    std::vector<CsaVerifyProbe> verifyProbes;

    if (diagnostics) {
        ++binding.diagCalls;
        verifyProbes.reserve(std::min<size_t>(size / kTsPacketSize, 64));
    }
    const size_t bufferRemainder = size % kTsPacketSize;
    if (diagnostics && bufferRemainder != 0) ++binding.diagUnalignedBuffers;

    for (size_t offset = 0; offset + kTsPacketSize <= size; offset += kTsPacketSize) {
        uint8_t* packet = data + offset;
        if (packet[0] != 0x47) {
            if (diagnostics) ++binding.diagBadSyncPackets;
            continue;
        }

        result->packets_seen++;
        const uint16_t pid = parse_pid(packet);
        if (binding.tsMonitor) binding.tsMonitor->before(packet);
        const bool payloadStart = (packet[1] & 0x40) != 0;
        const uint8_t scramblingControl = static_cast<uint8_t>((packet[3] >> 6) & 0x03);

        switch (scramblingControl) {
            case 0: result->packets_clear++; break;
            default: result->packets_scrambled++; break;
        }

        if (diagnostics) {
            const bool tei = (packet[1] & 0x80) != 0;
            const uint8_t adaptationControl = static_cast<uint8_t>((packet[3] >> 4) & 0x03);
            const uint8_t continuityCounter = static_cast<uint8_t>(packet[3] & 0x0F);
            if (tei) ++binding.diagTeiPackets;
            if (scramblingControl != 0) ++binding.diagScrambledPackets;

            size_t diagnosticPayloadSize = 0;
            bool validAdaptation = true;
            if (adaptationControl == 0) {
                validAdaptation = false;
            } else if (adaptationControl == 1) {
                diagnosticPayloadSize = kTsPacketSize - 4;
            } else if (adaptationControl == 3) {
                const size_t adaptationLength = packet[4];
                if (5 + adaptationLength > kTsPacketSize) {
                    validAdaptation = false;
                } else {
                    const size_t diagnosticPayloadOffset = 5 + adaptationLength;
                    if (diagnosticPayloadOffset < kTsPacketSize) {
                        diagnosticPayloadSize = kTsPacketSize - diagnosticPayloadOffset;
                    }
                }
            }

            if (!validAdaptation) {
                ++binding.diagBadAdaptationPackets;
            } else if (diagnosticPayloadSize > 0) {
                ++binding.diagPayloadPackets;
                if ((diagnosticPayloadSize % 8) != 0) {
                    ++binding.diagNonModulo8Payloads;
                    if (scramblingControl == 2 || scramblingControl == 3) {
                        ++binding.diagScrambledNonModulo8Payloads;
                        binding.diagSamplePid = pid;
                        binding.diagSampleScrambling = scramblingControl;
                        binding.diagSampleAdaptation = adaptationControl;
                        binding.diagSamplePayload = static_cast<uint16_t>(diagnosticPayloadSize);
                        binding.diagSampleCc = continuityCounter;
                        binding.diagSamplePusi = payloadStart;
                        binding.diagSampleTei = tei;
                    }
                }
            }
        }

        size_t payloadSize = 0;
        const uint8_t* payload = ts_payload(packet, &payloadSize);

        if (payload && payloadSize > 0) {
            bool knownEcmPid = false;
            for (const auto& ecm : binding.ecmPids) {
                if (ecm.pid == pid) {
                    knownEcmPid = true;
                    break;
                }
            }
            bool knownEmmPid = false;
            for (const auto& emm : binding.emmPids) {
                if (emm.pid == pid) {
                    knownEmmPid = true;
                    break;
                }
            }

            // v196 adds CAT (PID 1) and the CAT-selected EMM PIDs to the same
            // low-volume PSI path. Video/audio packets still never enter the
            // section assembler, preserving the v180 CA hot path.
            const bool parsePsiPid = pid == 0x0000 || pid == 0x0001 ||
                pid == binding.pmtPid || knownEcmPid || knownEmmPid ||
                (binding.serviceId == 0 && binding.pmtPid == kNullPid);
            if (parsePsiPid) {
                auto sections = binding.assemblers[pid].push(payload, payloadSize, payloadStart);
                for (const auto& section : sections) {
                    if (section.empty()) continue;
                    if (pid == 0x0000 && section[0] == 0x00) {
                        parse_pat_section(section, binding);
                    } else if (pid == 0x0001 && section[0] == 0x01) {
                        parse_cat_section(section, binding);
                    } else if (knownEmmPid && section[0] >= 0x82 && section[0] <= 0x8F) {
                        const EcmDescriptor emm = descriptor_for_emm_pid(binding, pid);
                        if (is_irdeto_caid(emm.caid)) {
                            (void)forward_irdeto_emm(binding.clientKey, stream_id,
                                                     binding.serviceId, emm, section, auSession);
                        }
                    } else if (section[0] == 0x02) {
                        const uint16_t sectionServiceId = section.size() >= 5
                            ? static_cast<uint16_t>((section[3] << 8) | section[4]) : 0;
                        if (!binding.serviceId || sectionServiceId == binding.serviceId) {
                            binding.pmtPid = pid;
                            parse_pmt_section(section, binding);
                        }
                    } else if ((section[0] == 0x80 || section[0] == 0x81) && knownEcmPid) {
                        sawEcm = true;
                        const std::string signature = ecm_signature(section);
                        // Repeated copies of an ECM section are normal. Once that exact
                        // ECM has already produced a valid CW there is no reason to send
                        // it to OSCam again; wait for a genuinely new ECM signature.
                        if (!binding.lastSuccessfulEcmSignature.empty() &&
                            signature == binding.lastSuccessfulEcmSignature) {
                            continue;
                        }
                        const EcmDescriptor ecm = descriptor_for_pid(binding, pid);
                        EcmQueueItem item;
                        item.streamId = stream_id;
                        item.serviceId = binding.serviceId;
                        item.caid = ecm.caid;
                        item.provid = ecm.provid;
                        item.ecmPid = ecm.pid;
                        item.section = section;
                        item.signature = signature;
                        item.queuedMs = monotonic_ms();
                        item.isIrdeto = is_irdeto_caid(item.caid);
                        if (item.isIrdeto) {
                            item.hasIrdetoChid = extract_irdeto_chid(section, item.irdetoChid);
                            if (item.hasIrdetoChid) {
                                if (binding.irdetoChidSelected &&
                                    binding.selectedIrdetoChid != item.irdetoChid) {
                                    continue;
                                }
                                const auto rejected = binding.rejectedIrdetoChidUntilMs.find(item.irdetoChid);
                                if (!binding.irdetoChidSelected && rejected != binding.rejectedIrdetoChidUntilMs.end()) {
                                    if (item.queuedMs < rejected->second) continue;
                                    binding.rejectedIrdetoChidUntilMs.erase(rejected);
                                }
                            }
                        }
                        ++binding.ecmRequests;
                        enqueue_ecm(inst, binding.clientKey, session, std::move(item));
                    }
                }
            }
        }

        if (scramblingControl == 0 || scramblingControl == 1) {
            if (scramblingControl == 1) waitingForKey = true;
            continue;
        }

        // The v177+ CA hook receives the selected SPTS. Keep the PMT-derived
        // payload guard as an additional safety check so only elementary/PCR PIDs
        // belonging to this service can ever be descrambled with its CW.
        if (!binding.servicePayloadPids.empty() &&
            binding.servicePayloadPids.count(pid) == 0) {
            continue;
        }

        size_t scrambledPayloadSize = 0;
        uint8_t* scrambledPayload = ts_payload_mut(packet, &scrambledPayloadSize);
        if (!scrambledPayload || scrambledPayloadSize == 0) {
            // v184: TSC describes scrambling of TS payload. Selected service
            // packets that contain only an adaptation field have no payload to
            // decrypt, so do not leak stale EVEN/ODD TSC bits to downstream
            // remultiplexers. Keep header/adaptation/PCR/CC bytes untouched.
            const uint8_t adaptationControl = static_cast<uint8_t>((packet[3] >> 4) & 0x03);
            const bool validNoPayload = adaptationControl == 2 ||
                (adaptationControl == 3 &&
                 static_cast<size_t>(5 + packet[4]) == kTsPacketSize);
            if (validNoPayload) {
                packet[3] &= 0x3F;
                result->packets_changed++;
                changed = true;
                continue;
            }
            waitingForKey = true;
            continue;
        }

        if (is_fast_ecm_caid(binding.defaultCaid) &&
            (scramblingControl == 2 || scramblingControl == 3) &&
            binding.fastEcmObservedParity != scramblingControl) {
            binding.fastEcmObservedParity = scramblingControl;
            ControlWordSlot& enteringSlot =
                scramblingControl == 3 ? binding.odd : binding.even;
            if (enteringSlot.pendingValid) {
                auto& pendingBatch = scramblingControl == 3
                    ? binding.csaBatch.odd : binding.csaBatch.even;
                size_t& pendingCount = scramblingControl == 3
                    ? binding.csaBatch.oddCount : binding.csaBatch.evenCount;
                const size_t beforeDrain = pendingCount;
                const bool activated = dvbstreamer5::ca::newcamd::activatePendingCw(
                    enteringSlot, pendingCount,
                    [&] {
                        decrypt_csa_batch_chunk(enteringSlot, pendingBatch, pendingCount,
                                                false, binding, diagnostics);
                    },
                    [&](uint8_t mode, const uint8_t* bytes) {
                        install_control_word(enteringSlot, mode, bytes);
                    });
                if (!activated) {
                    // Leave the new packet scrambled rather than mixing generations.
                    binding.fastEcmObservedParity = 0;
                    waitingForKey = true;
                    continue;
                }
                binding.fastEcmBoundaryDrainedPackets += beforeDrain;
                ++binding.cwUpdates;
                ++binding.fastEcmPendingActivations;
                // This is the normal CW transition, not an error. Keep it
                // off the synchronous stderr path unless debug is requested.
                if (diagnostics) {
                    std::cerr << "NEWCAMD FASTECM ACTIVATE: stream=" << stream_id
                              << " sid=" << binding.serviceId
                              << " parity=" << (scramblingControl == 3 ? "ODD" : "EVEN")
                              << " activations=" << binding.fastEcmPendingActivations
                              << std::endl;
                }
            }
        }

        if (irdetoBuffer &&
            dvbstreamer5::ca::newcamd::IrdetoCwBufferPolicy::isScrambledParity(
                scramblingControl) &&
            binding.irdetoObservedTsc != scramblingControl) {
            ControlWordSlot& enteringSlot =
                scramblingControl == 3 ? binding.odd : binding.even;
            const bool activate =
                dvbstreamer5::ca::newcamd::IrdetoCwBufferPolicy::shouldActivate(
                    enteringSlot.pendingValid, binding.irdetoObservedTsc,
                    scramblingControl);
            binding.irdetoObservedTsc = scramblingControl;
            if (activate) {
                // Flush old-parity lanes in this TS batch before replacing
                // the key, otherwise old encrypted bytes see the new CW.
                auto& pendingBatch = scramblingControl == 3
                    ? binding.csaBatch.odd : binding.csaBatch.even;
                size_t& pendingCount = scramblingControl == 3
                    ? binding.csaBatch.oddCount : binding.csaBatch.evenCount;
                decrypt_csa_batch_chunk(
                    enteringSlot, pendingBatch, pendingCount, false,
                    binding, diagnostics);
                install_control_word(
                    enteringSlot, enteringSlot.pendingEcmMode,
                    enteringSlot.pendingCw.data());
                enteringSlot.pendingValid = false;
                enteringSlot.pendingEcmMode = 0;
                enteringSlot.pendingCw.fill(0);
                ++binding.cwUpdates;
                ++binding.irdetoCwActivations;
                if (diagnostics) {
                    std::cerr << "NEWCAMD IRDETO CW ACTIVATE: stream="
                              << stream_id << " sid=" << binding.serviceId
                              << " parity=" << (scramblingControl == 3 ? "ODD" : "EVEN")
                              << " activations=" << binding.irdetoCwActivations
                              << std::endl;
                }
            }
        }

        ControlWordSlot& slot = scramblingControl == 3 ? binding.odd : binding.even;
        if (!slot.valid || !slot.scalarKey || !slot.bsKey) {
            if (binding.tsMonitor) binding.tsMonitor->missingKey();
            waitingForKey = true;
            continue;
        }

        if (diagnostics) {
            if (scramblingControl == 3)
                ++binding.diagDecryptOddPackets;
            else
                ++binding.diagDecryptEvenPackets;

            if (payloadStart && scrambledPayloadSize >= 3 &&
                scrambledPayloadSize <= (kTsPacketSize - 4)) {
                CsaVerifyProbe probe;
                probe.decryptedPayload = scrambledPayload;
                probe.payloadSize = scrambledPayloadSize;
                probe.pid = pid;
                probe.scramblingControl = scramblingControl;
                std::memcpy(probe.encryptedPayload.data(), scrambledPayload, scrambledPayloadSize);
                verifyProbes.push_back(std::move(probe));
            }
        }

        auto& batch = scramblingControl == 3 ? binding.csaBatch.odd : binding.csaBatch.even;
        size_t& batchCount = scramblingControl == 3 ? binding.csaBatch.oddCount : binding.csaBatch.evenCount;
        const size_t batchCapacity = binding.csaBatch.capacity();
        if (batchCapacity == 0) {
            waitingForKey = true;
            continue;
        }

        // Persistent scratch only: pointers reference the caller-owned TS buffer
        // and remain valid until process_ts returns. No allocations occur here.
        // v199 immediately decrypts a *full native* bitslice chunk, resets the
        // scratch counter, then keeps scanning the same caller buffer.  This is
        // safe for arbitrary process_ts sizes and eliminates v198's overflow
        // guard that could leave packets untouched once one parity hit capacity.
        batch[batchCount].data = scrambledPayload;
        batch[batchCount].len = static_cast<unsigned int>(scrambledPayloadSize);
        ++batchCount;

        packet[3] &= 0x3F;
        result->packets_changed++;
        changed = true;

        if (batchCount == batchCapacity) {
            decrypt_csa_batch_chunk(
                slot, batch, batchCount, true, binding, diagnostics);
        }
    }

    // Flush only the residual parity tails here. Full native chunks were
    // already decrypted in-place while scanning the wide CA input batch.
    decrypt_csa_batch_chunk(
        binding.even, binding.csaBatch.even, binding.csaBatch.evenCount,
        false, binding, diagnostics);
    decrypt_csa_batch_chunk(
        binding.odd, binding.csaBatch.odd, binding.csaBatch.oddCount,
        false, binding, diagnostics);

    if (diagnostics) {
        for (const auto& probe : verifyProbes) verify_csa_probe(binding, probe);
    }

    if (binding.tsMonitor) {
        // The CA plugin sees service-selected TS before and after its in-place
        // CSA operation. This does not inspect downstream UDP/HLS network loss.
        for (size_t offset = 0; offset + kTsPacketSize <= size; offset += kTsPacketSize) {
            binding.tsMonitor->after(data + offset);
        }
        const uint64_t tsNow = monotonic_ms();
        if (binding.tsMonitorLastLogMs == 0 ||
            tsNow - binding.tsMonitorLastLogMs >= 1000) {
            const auto& c = binding.tsMonitor->counters();
            const auto& p = binding.tsMonitorPrevious;
            // All counters here are interval deltas, except the explicitly
            // cumulative ECM peak. One service-independent line per second.
            std::cerr << "CA V238 MONITOR: stream=" << stream_id
                      << " sid=" << binding.serviceId
                      << " window_ms=" << (binding.tsMonitorLastLogMs
                          ? tsNow - binding.tsMonitorLastLogMs : 0)
                      << " in_packets=" << c.in_packets - p.in_packets
                      << " in_tei=" << c.in_tei - p.in_tei
                      << " in_bad_afc=" << c.in_bad_afc - p.in_bad_afc
                      << " in_cc_gaps=" << c.in_cc_gaps - p.in_cc_gaps
                      << " in_cc_repeats=" << c.in_cc_repeats - p.in_cc_repeats
                      << " in_discont=" << c.in_discontinuities - p.in_discontinuities
                      << " in_pcr_backwards=" << c.in_pcr_backwards - p.in_pcr_backwards
                      << " in_pcr_jump_gt_1s=" << c.in_pcr_jump_gt_1s - p.in_pcr_jump_gt_1s
                      << " in_scrambled=" << c.in_scrambled - p.in_scrambled
                      << " parity_changes=" << c.parity_changes - p.parity_changes
                      << " no_key_packets=" << c.missing_key_packets - p.missing_key_packets
                      << " post_packets=" << c.post_packets - p.post_packets
                      << " post_still_scrambled=" << c.post_still_scrambled - p.post_still_scrambled
                      << " post_pes_ok=" << c.post_pes_ok - p.post_pes_ok
                      << " post_pes_bad=" << c.post_pes_bad - p.post_pes_bad
                      << " nal_headers=" << c.post_video_nal_headers - p.post_video_nal_headers
                      << " nal_bad=" << c.post_video_nal_bad - p.post_video_nal_bad
                      << " ecm_found=" << c.cw_responses - p.cw_responses
                      << " ecm_not_found=" << c.ecm_not_found - p.ecm_not_found
                      << " ecm_over_500ms=" << c.ecm_latency_slow - p.ecm_latency_slow
                      << " ecm_peak_ms_total=" << c.ecm_latency_max_ms
                      << std::endl;
            binding.tsMonitorPrevious = c;
            binding.tsMonitorLastLogMs = tsNow;
        }
    }

    const uint64_t diagNowMs = diagnostics ? monotonic_ms() : 0;
    if (diagnostics && (binding.diagLastLogMs == 0 || diagNowMs - binding.diagLastLogMs >= 1000)) {
        binding.diagLastLogMs = diagNowMs;
        std::cerr
            << "CA TS DIAG: stream=" << stream_id
            << " calls=" << binding.diagCalls
            << " buffer_size=" << size
            << " remainder=" << bufferRemainder
            << " unaligned_buffers=" << binding.diagUnalignedBuffers
            << " bad_sync=" << binding.diagBadSyncPackets
            << " tei=" << binding.diagTeiPackets
            << " bad_afc=" << binding.diagBadAdaptationPackets
            << " payload_packets=" << binding.diagPayloadPackets
            << " nonmod8=" << binding.diagNonModulo8Payloads
            << " scrambled=" << binding.diagScrambledPackets
            << " scrambled_nonmod8=" << binding.diagScrambledNonModulo8Payloads
            << " bs_native=" << dvbcsa_bs_batch_size()
            << " bs_full_chunks=" << binding.diagBsFullChunks
            << " bs_tail_chunks=" << binding.diagBsTailChunks
            << " scalar_tail_packets=" << binding.diagScalarTailPackets
            << " icam_forced_bs_chunks=" << binding.diagIcamForcedBitsliceChunks
            << " sample_pid=" << binding.diagSamplePid
            << " sample_sc=" << static_cast<unsigned>(binding.diagSampleScrambling)
            << " sample_afc=" << static_cast<unsigned>(binding.diagSampleAdaptation)
            << " sample_payload=" << binding.diagSamplePayload
            << " sample_mod8=" << (binding.diagSamplePayload % 8)
            << " sample_cc=" << static_cast<unsigned>(binding.diagSampleCc)
            << " sample_pusi=" << (binding.diagSamplePusi ? 1 : 0)
            << " sample_tei=" << (binding.diagSampleTei ? 1 : 0)
            << " fast_tsc=" << static_cast<unsigned>(binding.fastEcmObservedParity)
            << " fast_activations=" << binding.fastEcmPendingActivations
             << " fast_boundary_drained_packets=" << binding.fastEcmBoundaryDrainedPackets
            << " fast_zero_skips=" << binding.fastEcmZeroCwSkips
             << " ordinary_videoguard_zero_skips=" << binding.ordinaryVideoGuardZeroSkips
            << " fast_unchanged_skips=" << binding.fastEcmUnchangedCwSkips
            << " irdeto_cw_buffer=" << (irdetoBuffer ? 1 : 0)
            << " irdeto_staged=" << binding.irdetoCwStages
            << " irdeto_activated=" << binding.irdetoCwActivations
            << " irdeto_zero_skips=" << binding.irdetoZeroSkips
            << " irdeto_unchanged_skips=" << binding.irdetoSameCwSkips
            << std::endl;
        std::cerr
            << "CSA VERIFY: stream=" << stream_id
            << " decrypt_even=" << binding.diagDecryptEvenPackets
            << " decrypt_odd=" << binding.diagDecryptOddPackets
            << " pusi_checked=" << binding.diagPusiChecked
            << " pes_ok=" << binding.diagPesOk
            << " pes_bad=" << binding.diagPesBad
            << " swapped_pes_ok=" << binding.diagParitySwapPesOk
            << " even_to_odd=" << binding.diagParitySwapEvenToOdd
            << " odd_to_even=" << binding.diagParitySwapOddToEven
            << " sample_pid=" << binding.diagVerifySamplePid
            << std::endl;
    }

    // Report only sustained missing-key periods, not transient TS startup.
    // This does not clear, extend, install or reuse any control word.
    if (waitingForKey) {
        const uint64_t now = monotonic_ms();
        if (binding.healthWaitingSinceMs == 0)
            binding.healthWaitingSinceMs = now;
        const uint64_t elapsed = now >= binding.healthWaitingSinceMs
            ? now - binding.healthWaitingSinceMs : 0;
        if (elapsed >= 1000 &&
            (binding.healthLastWaitingLogMs == 0 ||
             now < binding.healthLastWaitingLogMs ||
             now - binding.healthLastWaitingLogMs >= 10000)) {
            binding.healthLastWaitingLogMs = now;
            std::cerr << "CA HEALTH WARNING: event=missing_parity_key"
                      << " stream=" << stream_id
                      << " sid=" << binding.serviceId
                      << " duration_ms=" << elapsed
                      << " even_valid=" << (binding.even.valid ? 1 : 0)
                      << " odd_valid=" << (binding.odd.valid ? 1 : 0)
                      << " no_cw_replies=" << binding.healthNoCwReplies
                      << std::endl;
        }
    } else if (binding.healthWaitingSinceMs != 0) {
        const uint64_t now = monotonic_ms();
        const uint64_t elapsed = now >= binding.healthWaitingSinceMs
            ? now - binding.healthWaitingSinceMs : 0;
        if (elapsed >= 1000) {
            std::cerr << "CA HEALTH RECOVERED: event=missing_parity_key"
                      << " stream=" << stream_id
                      << " sid=" << binding.serviceId
                      << " duration_ms=" << elapsed
                      << std::endl;
        }
        binding.healthWaitingSinceMs = 0;
        binding.healthLastWaitingLogMs = 0;
    }

    if (changed) {
        write_status(result, "BACKEND_ACTIVE");
        return DVBSTREAMER5_CA_RESULT_OK;
    }
    if (waitingForKey) {
        const std::string detail = session->lastError.empty() ? "WAITING_FOR_CW" : "WAITING_FOR_CW: " + session->lastError;
        write_status(result, detail);
        return DVBSTREAMER5_CA_RESULT_RETRY;
    }
    if (sawEcm) {
        write_status(result, "ECM_SEEN_NO_CW");
        return DVBSTREAMER5_CA_RESULT_RETRY;
    }
    write_status(result, "NO_SCRAMBLED_PAYLOAD");
    return DVBSTREAMER5_CA_RESULT_PASSTHROUGH;
}

static const char* newcamd_status_json(void* instance) {
    static thread_local std::string status;
    auto* inst = static_cast<NewcamdInstance*>(instance);
    if (!inst) {
        status = "{\"status\":\"disconnected\",\"clients\":0}";
        return status.c_str();
    }

    std::vector<std::shared_ptr<NewcamdSession>> sessions;
    std::vector<std::shared_ptr<NewcamdAuSession>> auSessions;
    std::vector<std::shared_ptr<ServiceBinding>> services;
    size_t readers = 0;
    {
        std::lock_guard<std::mutex> lock(inst->mutex);
        readers = inst->readersByClient.size();
        for (const auto& entry : inst->sessionsByStream) if (entry.second) sessions.push_back(entry.second);
        for (const auto& entry : inst->auSessionsByClient) if (entry.second) auSessions.push_back(entry.second);
        for (const auto& entry : inst->servicesByStream) if (entry.second) services.push_back(entry.second);
    }

    size_t connected = 0;
    size_t authenticated = 0;
    size_t evenKeys = 0;
    size_t oddKeys = 0;
    size_t pendingEcms = 0;
    std::uint64_t fastEcmIgnoredHalves = 0;
    std::uint64_t fastEcmStages = 0;
    std::uint64_t fastEcmActivations = 0;
    for (const auto& session : sessions) {
        if (!session || !session->connected.load()) continue;
        ++connected;
        if (session->client && session->client->authenticated()) ++authenticated;
        std::lock_guard<std::mutex> queueLock(session->ecmMutex);
        pendingEcms += session->ecmQueue.size() + (session->ecmInFlight ? 1 : 0);
    }
    size_t auConnected = 0;
    size_t auEnabled = 0;
    uint64_t emmSent = 0;
    uint64_t emmAcked = 0;
    uint64_t emmQueued = 0;
    uint64_t emmDuplicateDrops = 0;
    uint64_t emmQueueDrops = 0;
    uint64_t emmFilterDrops = 0;
    uint64_t emmSendErrors = 0;
    for (const auto& au : auSessions) {
        if (!au) continue;
        if (au->connected.load()) ++auConnected;
        if (au->client && au->client->au_enabled()) ++auEnabled;
        std::lock_guard<std::mutex> auLock(au->mutex);
        emmSent += au->emmSent;
        emmAcked += au->emmAcked;
        emmQueued += au->emmQueue.size() + (au->emmInFlight ? 1 : 0);
        emmDuplicateDrops += au->emmDuplicateDrops;
        emmQueueDrops += au->emmQueueDrops;
        emmFilterDrops += au->emmFilterDrops;
        emmSendErrors += au->emmSendErrors;
    }
    for (const auto& binding : services) {
        std::lock_guard<std::mutex> serviceLock(binding->mutex);
        if (binding->even.valid) ++evenKeys;
        if (binding->odd.valid) ++oddKeys;
        fastEcmIgnoredHalves += binding->fastEcmIgnoredHalves;
        fastEcmStages += binding->fastEcmStages;
        fastEcmActivations += binding->fastEcmPendingActivations;
    }
    const auto cwBrokerStats = inst->cwBroker.stats();
    const std::string state = connected ? "connected" : (readers ? "ready" : "disconnected");
    status = "{\"status\":\"" + state +
             "\",\"clients\":" + std::to_string(connected) +
             ",\"readers\":" + std::to_string(readers) +
             ",\"service_sessions\":" + std::to_string(connected) +
             ",\"max_sessions_per_reader\":" + std::to_string(kMaxSessionsPerReader) +
             ",\"session_mode\":\"per-service-tcp\"" +
             ",\"au_sessions\":" + std::to_string(auConnected) +
             ",\"au_enabled\":" + std::to_string(auEnabled) +
             ",\"emm_sent\":" + std::to_string(emmSent) +
             ",\"emm_acked\":" + std::to_string(emmAcked) +
             ",\"emm_queued\":" + std::to_string(emmQueued) +
             ",\"emm_duplicate_drops\":" + std::to_string(emmDuplicateDrops) +
             ",\"emm_queue_drops\":" + std::to_string(emmQueueDrops) +
             ",\"emm_filter_drops\":" + std::to_string(emmFilterDrops) +
             ",\"emm_send_errors\":" + std::to_string(emmSendErrors) +
             ",\"authenticated_clients\":" + std::to_string(authenticated) +
             ",\"streams\":" + std::to_string(services.size()) +
             ",\"pending_ecms\":" + std::to_string(pendingEcms) +
             ",\"shared_cw_broker_enabled\":" + std::string(sharedCwBrokerEnabled() ? "true" : "false") +
             ",\"shared_cw_cache_hits\":" + std::to_string(cwBrokerStats.hits) +
             ",\"shared_cw_cache_misses\":" + std::to_string(cwBrokerStats.misses) +
             ",\"shared_cw_cache_stores\":" + std::to_string(cwBrokerStats.stores) +
             ",\"shared_cw_cache_expired\":" + std::to_string(cwBrokerStats.expired) +
             ",\"shared_cw_cache_entries\":" + std::to_string(cwBrokerStats.entries) +
             ",\"fast_ecm_ignored_halves\":" + std::to_string(fastEcmIgnoredHalves) +
             ",\"fast_ecm_stages\":" + std::to_string(fastEcmStages) +
             ",\"fast_ecm_activations\":" + std::to_string(fastEcmActivations) +
             ",\"even_keys\":" + std::to_string(evenKeys) +
             ",\"odd_keys\":" + std::to_string(oddKeys) +
             ",\"newcamd_authenticated\":" + std::string(authenticated ? "true" : "false") +
             "}";
    return status.c_str();
}

static const dvbstreamer5_ca_backend_api_v1 api = {
    DVBSTREAMER5_CA_BACKEND_ABI_V1,
    "newcamd",
    "Newcamd OSCAM Client",
    "Monk",
    DVBSTREAMER5_CA_CAP_TS_INPLACE | DVBSTREAMER5_CA_CAP_MULTI_SERVICE |
    DVBSTREAMER5_CA_CAP_PARALLEL_TS,
    newcamd_create,
    newcamd_destroy,
    newcamd_open_reader,
    newcamd_close_reader,
    newcamd_start_service,
    newcamd_stop_service,
    newcamd_process_ts,
    newcamd_status_json
};

const dvbstreamer5_ca_backend_api_v1* dvbstreamer5_ca_backend_get_api_v1(void) {
    return &api;
}

}
