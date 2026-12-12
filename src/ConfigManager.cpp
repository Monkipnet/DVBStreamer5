#include "ConfigManager.h"
#include "CamSettingsPolicy.h"
#include "media/HardwareCiSlotPolicy.h"
#include "media/NativeTickerOverlay.h"
#include "media/BroadcastGraphics.h"
#include "AutoTranscodePolicy.h"
#include "UdpInputFirewall.h"
#include "utils.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <array>
#include <vector>
#include <set>
#include <regex>
#include <cerrno>
#include <cstring>
#include <cstdlib>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

// Persistent configuration handling: normalize endpoints on input, validate bounded
// numeric fields, protect UI credentials, and serialize only options consumed by the
// current runtime. Legacy/unknown JSON members are intentionally ignored.

namespace {

bool usesUdpEndpointFields(const std::string& outputType) {
    const std::string type = toLower(outputType);
    return type == "udp" || type == "udp-cbr" || type == "udp-vbr" || type == "rtp";
}

void normalizeOutputEndpoint(std::string& outputHost, int& outputPort, const std::string& outputType) {
    if (!usesUdpEndpointFields(outputType)) return;
    std::string normalizedHost;
    int normalizedPort = outputPort;
    if (normalizeUdpEndpoint(outputHost, outputPort, normalizedHost, normalizedPort)) {
        outputHost = normalizedHost;
        outputPort = normalizedPort;
    }
}

constexpr const char* kUiPasswordPrefix = "enc:v1:";
constexpr size_t kUiPasswordKeyBytes = 32;
constexpr size_t kUiPasswordNonceBytes = 12;
constexpr size_t kUiPasswordTagBytes = 16;

std::filesystem::path uiPasswordKeyPath(const std::filesystem::path& configPath) {
    return configPath.parent_path() / "dvbstreamer5-ui.key";
}

std::filesystem::path subscriberConfigPath(const std::filesystem::path& configPath) {
    return configPath.parent_path() / "dvbstreamer5-subscribers.json";
}

std::string hexEncode(const unsigned char* data, size_t size) {
    static constexpr char digits[] = "0123456789abcdef";
    std::string out;
    out.resize(size * 2);
    for (size_t i = 0; i < size; ++i) {
        out[i * 2] = digits[(data[i] >> 4) & 0x0F];
        out[i * 2 + 1] = digits[data[i] & 0x0F];
    }
    return out;
}

int hexNibble(char ch) {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

bool hexDecode(const std::string& text, std::vector<unsigned char>& out) {
    if ((text.size() & 1U) != 0) return false;
    out.resize(text.size() / 2);
    for (size_t i = 0; i < out.size(); ++i) {
        const int hi = hexNibble(text[i * 2]);
        const int lo = hexNibble(text[i * 2 + 1]);
        if (hi < 0 || lo < 0) return false;
        out[i] = static_cast<unsigned char>((hi << 4) | lo);
    }
    return true;
}

bool readUiPasswordKey(
    const std::filesystem::path& path,
    std::array<unsigned char, kUiPasswordKeyBytes>& key) {
    std::ifstream input(path, std::ios::binary);
    if (!input.is_open()) return false;
    input.read(reinterpret_cast<char*>(key.data()), static_cast<std::streamsize>(key.size()));
    if (input.gcount() != static_cast<std::streamsize>(key.size())) return false;
    char extra = 0;
    if (input.read(&extra, 1)) return false;
    ::chmod(path.c_str(), S_IRUSR | S_IWUSR);
    return true;
}

bool createUiPasswordKey(
    const std::filesystem::path& path,
    std::array<unsigned char, kUiPasswordKeyBytes>& key) {
    if (RAND_bytes(key.data(), static_cast<int>(key.size())) != 1) {
        std::cerr << "Unable to generate UI password encryption key" << std::endl;
        return false;
    }

    const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL, S_IRUSR | S_IWUSR);
    if (fd < 0) {
        if (errno == EEXIST) return readUiPasswordKey(path, key);
        std::cerr << "Unable to create UI password key " << path
                  << ": " << std::strerror(errno) << std::endl;
        return false;
    }

    size_t offset = 0;
    while (offset < key.size()) {
        const ssize_t written = ::write(fd, key.data() + offset, key.size() - offset);
        if (written < 0) {
            if (errno == EINTR) continue;
            std::cerr << "Unable to write UI password key " << path
                      << ": " << std::strerror(errno) << std::endl;
            ::close(fd);
            ::unlink(path.c_str());
            return false;
        }
        offset += static_cast<size_t>(written);
    }
    ::fsync(fd);
    ::close(fd);
    ::chmod(path.c_str(), S_IRUSR | S_IWUSR);
    return true;
}

bool loadUiPasswordKey(
    const std::filesystem::path& configPath,
    bool allowCreate,
    std::array<unsigned char, kUiPasswordKeyBytes>& key) {
    const auto path = uiPasswordKeyPath(configPath);
    if (readUiPasswordKey(path, key)) return true;
    if (!allowCreate) {
        std::cerr << "UI password is encrypted but key file is missing or invalid: "
                  << path << std::endl;
        return false;
    }
    return createUiPasswordKey(path, key);
}

bool encryptUiPassword(
    const std::filesystem::path& configPath,
    const std::string& plaintext,
    std::string& encoded) {
    std::array<unsigned char, kUiPasswordKeyBytes> key{};
    if (!loadUiPasswordKey(configPath, true, key)) return false;

    std::array<unsigned char, kUiPasswordNonceBytes> nonce{};
    std::array<unsigned char, kUiPasswordTagBytes> tag{};
    if (RAND_bytes(nonce.data(), static_cast<int>(nonce.size())) != 1) return false;

    std::vector<unsigned char> ciphertext(plaintext.size() + 16);
    int produced = 0;
    int total = 0;
    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return false;
    bool ok =
        EVP_EncryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1 &&
        EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN, static_cast<int>(nonce.size()), nullptr) == 1 &&
        EVP_EncryptInit_ex(ctx, nullptr, nullptr, key.data(), nonce.data()) == 1 &&
        EVP_EncryptUpdate(ctx, ciphertext.data(), &produced,
            reinterpret_cast<const unsigned char*>(plaintext.data()),
            static_cast<int>(plaintext.size())) == 1;
    if (ok) {
        total = produced;
        ok = EVP_EncryptFinal_ex(ctx, ciphertext.data() + total, &produced) == 1;
        total += produced;
    }
    if (ok) {
        ok = EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_GET_TAG,
            static_cast<int>(tag.size()), tag.data()) == 1;
    }
    EVP_CIPHER_CTX_free(ctx);
    if (!ok) return false;
    ciphertext.resize(static_cast<size_t>(total));

    std::vector<unsigned char> blob;
    blob.reserve(nonce.size() + ciphertext.size() + tag.size());
    blob.insert(blob.end(), nonce.begin(), nonce.end());
    blob.insert(blob.end(), ciphertext.begin(), ciphertext.end());
    blob.insert(blob.end(), tag.begin(), tag.end());
    encoded = std::string(kUiPasswordPrefix) + hexEncode(blob.data(), blob.size());
    return true;
}

bool decryptUiPassword(
    const std::filesystem::path& configPath,
    const std::string& encoded,
    std::string& plaintext) {
    if (encoded.rfind(kUiPasswordPrefix, 0) != 0) {
        plaintext = encoded;
        return true;
    }

    std::array<unsigned char, kUiPasswordKeyBytes> key{};
    if (!loadUiPasswordKey(configPath, false, key)) return false;

    std::vector<unsigned char> blob;
    if (!hexDecode(encoded.substr(std::strlen(kUiPasswordPrefix)), blob) ||
        blob.size() < kUiPasswordNonceBytes + kUiPasswordTagBytes) {
        std::cerr << "Invalid encrypted UI password format" << std::endl;
        return false;
    }

    const unsigned char* nonce = blob.data();
    const size_t ciphertextSize = blob.size() - kUiPasswordNonceBytes - kUiPasswordTagBytes;
    const unsigned char* ciphertext = blob.data() + kUiPasswordNonceBytes;
    const unsigned char* tag = blob.data() + kUiPasswordNonceBytes + ciphertextSize;
    std::vector<unsigned char> output(ciphertextSize + 1);
    int produced = 0;
    int total = 0;

    EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
    if (!ctx) return false;
    bool ok =
        EVP_DecryptInit_ex(ctx, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) == 1 &&
        EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_IVLEN,
            static_cast<int>(kUiPasswordNonceBytes), nullptr) == 1 &&
        EVP_DecryptInit_ex(ctx, nullptr, nullptr, key.data(), nonce) == 1 &&
        EVP_DecryptUpdate(ctx, output.data(), &produced, ciphertext,
            static_cast<int>(ciphertextSize)) == 1;
    if (ok) {
        total = produced;
        ok = EVP_CIPHER_CTX_ctrl(ctx, EVP_CTRL_GCM_SET_TAG,
            static_cast<int>(kUiPasswordTagBytes), const_cast<unsigned char*>(tag)) == 1;
    }
    if (ok) {
        ok = EVP_DecryptFinal_ex(ctx, output.data() + total, &produced) == 1;
        total += produced;
    }
    EVP_CIPHER_CTX_free(ctx);
    if (!ok) {
        std::cerr << "Unable to decrypt UI password: authentication tag mismatch" << std::endl;
        return false;
    }
    plaintext.assign(reinterpret_cast<const char*>(output.data()), static_cast<size_t>(total));
    return true;
}

} // namespace

StreamOutputConfig StreamOutputConfig::fromJson(const Json::Value& root) {
    StreamOutputConfig output;
    output.outputType = root.get("output_type", "udp-cbr").asString();
    output.outputMode = root.get("output_mode", "listener").asString();
    output.outputHost = root.get("output_host", "127.0.0.1").asString();
    output.outputPort = root.get("output_port", 1234).asInt();
    output.interfaceAddress = root.get("interface_address", "").asString();
    output.srtLatencyMs = std::clamp(root.get("srt_latency_ms", 120).asInt(), 20, 60000);
    output.srtPassphrase = root.get("srt_passphrase", "").asString();
    output.srtStreamId = root.get("srt_streamid", "").asString();
    output.srtPbKeyLen = root.get("srt_pbkeylen", 16).asInt();
    if (output.srtPbKeyLen != 16 && output.srtPbKeyLen != 24 && output.srtPbKeyLen != 32) output.srtPbKeyLen = 16;
    normalizeOutputEndpoint(output.outputHost, output.outputPort, output.outputType);
    if (toLower(output.outputType) == "srt" && (!root.isMember("output_port") || output.outputPort <= 0 || output.outputPort > 65535)) {
        output.outputPort = 7001;
    }
    return output;
}

Json::Value StreamOutputConfig::toJson() const {
    Json::Value root;
    root["output_type"] = outputType;
    root["output_mode"] = outputMode;
    root["output_host"] = outputHost;
    root["output_port"] = outputPort;
    root["interface_address"] = interfaceAddress;
    root["srt_latency_ms"] = srtLatencyMs;
    root["srt_passphrase"] = srtPassphrase;
    root["srt_streamid"] = srtStreamId;
    root["srt_pbkeylen"] = srtPbKeyLen;
    return root;
}

MptsServiceConfig MptsServiceConfig::fromJson(const Json::Value& root) {
    MptsServiceConfig service;
    service.streamId = root.get("stream_id", "").asString();
    service.serviceId = root.get("service_id", 0).asUInt();
    if (service.serviceId > 0xFFFFU) service.serviceId = 0;
    return service;
}

Json::Value MptsServiceConfig::toJson() const {
    Json::Value root;
    root["stream_id"] = streamId;
    root["service_id"] = serviceId;
    return root;
}

MptsOutputConfig MptsOutputConfig::fromJson(const Json::Value& root) {
    MptsOutputConfig output;
    output.id = root.get("id", "").asString();
    output.name = root.get("name", output.id).asString();
    output.outputHost = root.get("output_host", "239.255.20.1").asString();
    output.outputPort = root.get("output_port", 5000).asInt();
    // Accept the same convenient host syntax as normal UDP outputs.
    std::string normalizedHost;
    int normalizedPort = output.outputPort;
    if (normalizeUdpEndpoint(output.outputHost, output.outputPort, normalizedHost, normalizedPort)) {
        output.outputHost = normalizedHost;
        output.outputPort = normalizedPort;
    }
    if (output.outputPort <= 0 || output.outputPort > 65535) output.outputPort = 5000;
    output.interfaceAddress = root.get("interface_address", "").asString();
    output.autoStart = root.get("auto_start", false).asBool();
    output.transportStreamId = std::clamp(root.get("transport_stream_id", 1).asUInt(), 1U, 0xFFFFU);
    output.originalNetworkId = std::clamp(root.get("original_network_id", 1).asUInt(), 1U, 0xFFFFU);
    output.serviceIdBase = std::clamp(root.get("service_id_base", 1).asUInt(), 1U, 0xFFFFU);
    output.pmtPidBase = std::clamp(root.get("pmt_pid_base", 0x1000).asUInt(), 0x20U, 0x1FFEU);
    if (root.isMember("services") && root["services"].isArray()) {
        std::set<std::string> seen;
        for (const auto& item : root["services"]) {
            auto service = MptsServiceConfig::fromJson(item);
            if (!service.streamId.empty() && seen.insert(service.streamId).second) {
                output.services.push_back(std::move(service));
            }
        }
    } else if (root.isMember("stream_ids") && root["stream_ids"].isArray()) {
        std::set<std::string> seen;
        for (const auto& item : root["stream_ids"]) {
            MptsServiceConfig service;
            service.streamId = item.asString();
            if (!service.streamId.empty() && seen.insert(service.streamId).second) {
                output.services.push_back(std::move(service));
            }
        }
    }
    // The packet-level mapper reserves 32 PID slots per service below the PMT
    // range. Keep v202.42 bounded and deterministic rather than silently
    // creating overlapping PID blocks.
    if (output.services.size() > 120) output.services.resize(120);
    if (!output.services.empty()) {
        const uint32_t countMinusOne = static_cast<uint32_t>(output.services.size() - 1);
        output.pmtPidBase = std::min<uint32_t>(output.pmtPidBase, 0x1FFEU - countMinusOne);
        output.serviceIdBase = std::min<uint32_t>(output.serviceIdBase, 0xFFFFU - countMinusOne);
    }
    return output;
}

Json::Value MptsOutputConfig::toJson() const {
    Json::Value root;
    root["id"] = id;
    root["name"] = name;
    root["output_host"] = outputHost;
    root["output_port"] = outputPort;
    root["interface_address"] = interfaceAddress;
    root["auto_start"] = autoStart;
    root["transport_stream_id"] = transportStreamId;
    root["original_network_id"] = originalNetworkId;
    root["service_id_base"] = serviceIdBase;
    root["pmt_pid_base"] = pmtPidBase;
    Json::Value list(Json::arrayValue);
    for (const auto& service : services) list.append(service.toJson());
    root["services"] = list;
    return root;
}

StreamConfig StreamConfig::fromJson(const Json::Value& root) {
    StreamConfig config;
    config.id = root.get("id", "").asString();
    config.name = root.get("name", "").asString();
    config.inputUri = root.get("input_uri", "").asString();
    config.backupInputUri = root.get("backup_input_uri", "").asString();
    config.backupInputType = root.get("backup_input_type", "").asString();
    if (config.backupInputType.empty()) {
        const std::string backupUri = config.backupInputUri;
        config.backupInputType =
            backupUri.empty()
                ? "url"
                : (backupUri.rfind("file://", 0) == 0 || backupUri.find("://") == std::string::npos
                ? "file"
                : "url");
    }
    config.backupFileLoop = root.get("backup_file_loop", false).asBool();
    config.outputType = root.get("output_type", "udp-cbr").asString();
    config.outputMode = root.get("output_mode", "listener").asString();
    config.outputHost = root.get("output_host", "127.0.0.1").asString();
    config.outputPort = root.get("output_port", 1234).asInt();
    normalizeOutputEndpoint(config.outputHost, config.outputPort, config.outputType);
    if (toLower(config.outputType) == "srt" && (!root.isMember("output_port") || config.outputPort <= 0 || config.outputPort > 65535)) {
        config.outputPort = 7001;
    }
    config.interfaceAddress = root.get("interface_address", "").asString();
    config.inputInterfaceAddressConfigured = root.isMember("input_interface_address");
    config.inputInterfaceAddress = root.get("input_interface_address", "").asString();
    config.inputMode = root.get("input_mode", "auto").asString();
    config.srtInputLatencyMs = std::clamp(root.get("srt_input_latency_ms", 120).asInt(), 20, 60000);
    config.srtInputPassphrase = root.get("srt_input_passphrase", "").asString();
    config.srtInputStreamId = root.get("srt_input_streamid", "").asString();
    config.srtInputPbKeyLen = root.get("srt_input_pbkeylen", 16).asInt();
    if (config.srtInputPbKeyLen != 16 && config.srtInputPbKeyLen != 24 && config.srtInputPbKeyLen != 32) config.srtInputPbKeyLen = 16;
    config.srtOutputLatencyMs = std::clamp(root.get("srt_output_latency_ms", 120).asInt(), 20, 60000);
    config.srtOutputPassphrase = root.get("srt_output_passphrase", "").asString();
    config.srtOutputStreamId = root.get("srt_output_streamid", "").asString();
    config.srtOutputPbKeyLen = root.get("srt_output_pbkeylen", 16).asInt();
    if (config.srtOutputPbKeyLen != 16 && config.srtOutputPbKeyLen != 24 && config.srtOutputPbKeyLen != 32) config.srtOutputPbKeyLen = 16;
    config.hlsAccessKeyMode = root.get("hls_access_key_mode", "none").asString();
    if (config.hlsAccessKeyMode != "header" && config.hlsAccessKeyMode != "query") {
        config.hlsAccessKeyMode = "none";
    }
    config.hlsAccessKeyName = root.get("hls_access_key_name",
        config.hlsAccessKeyMode == "query" ? "token" : "Authorization").asString();
    config.hlsAccessKeyValue = root.get("hls_access_key_value", "").asString();
    config.hlsUserAgent = root.get("hls_user_agent", "Mozilla/5.0 DVBStreamer5").asString();
    config.streamAuthMode = root.get("stream_auth_mode", "inherit").asString();
    if (config.streamAuthMode != "on" && config.streamAuthMode != "off")
        config.streamAuthMode = "inherit";
    config.httpTsInputJitterEnabled = root.get("http_ts_input_jitter_enabled", false).asBool();
    config.ipSourcePcrPassthrough = root.get("ip_source_pcr_passthrough", false).asBool();
    config.dvbSourcePcrPacing = root.get("dvb_source_pcr_pacing", false).asBool();
    config.testPattern = root.get("test_pattern", false).asBool();
    config.activationMode = toLower(root.get("activation_mode", "online").asString());
    if (config.activationMode != "ondemand") config.activationMode = "online";
    config.autoStart = root.get("auto_start", false).asBool();
    config.remapEnabled = root.get("remap_enabled", false).asBool();
    config.cbr = root.get("cbr", true).asBool();
    config.targetBitrate = root.get("target_bitrate", Json::UInt64(2000000)).asUInt64();
    config.transcodeEnabled = root.get("transcode_enabled", false).asBool();
    config.transcodeResolution = root.get("transcode_resolution", "1920x1080").asString();
    config.transcodeVideoCodec = toLower(root.get("transcode_video_codec", "h264").asString());
    if (config.transcodeVideoCodec == "h265") config.transcodeVideoCodec = "hevc";
    if (config.transcodeVideoCodec != "h264" && config.transcodeVideoCodec != "hevc" &&
        config.transcodeVideoCodec != "copy") {
        config.transcodeVideoCodec = "h264";
    }
    config.transcodeVideoEncoder = toLower(root.get("transcode_video_encoder", "auto").asString());
    if (config.transcodeVideoEncoder == "x264" || config.transcodeVideoEncoder == "x265")
        config.transcodeVideoEncoder = "cpu";
    if (config.transcodeVideoEncoder == "intel") config.transcodeVideoEncoder = "qsv";
    if (config.transcodeVideoEncoder != "auto" && config.transcodeVideoEncoder != "cpu" &&
        config.transcodeVideoEncoder != "nvenc" && config.transcodeVideoEncoder != "qsv" &&
        config.transcodeVideoEncoder != "vaapi") {
        config.transcodeVideoEncoder = "auto";
    }
    config.transcodeVideoDecoder = toLower(root.get("transcode_video_decoder", "auto").asString());
    if (config.transcodeVideoDecoder != "auto" &&
        config.transcodeVideoDecoder != "ittiam" &&
        config.transcodeVideoDecoder != "openh264" &&
        config.transcodeVideoDecoder != "ffmpeg" &&
        config.transcodeVideoDecoder != "intel_hw" &&
        config.transcodeVideoDecoder != "nvidia_hw")
        config.transcodeVideoDecoder = "auto";
    config.transcodeVideoBitrate = root.get("transcode_video_bitrate", Json::UInt64(6000000)).asUInt64();
    config.transcodeFps = root.get("transcode_fps", 25.0).asDouble();
    if (!std::isfinite(config.transcodeFps) || config.transcodeFps < 1.0 ||
        config.transcodeFps > 60.0) config.transcodeFps = 25.0;
    config.transcodeDeinterlace = root.get("transcode_deinterlace", true).asBool();
    config.transcodeDeinterlaceMode = toLower(root.get("transcode_deinterlace_mode", "legacy").asString());
    if (config.transcodeDeinterlaceMode != "legacy" && config.transcodeDeinterlaceMode != "off" &&
        config.transcodeDeinterlaceMode != "25p" && config.transcodeDeinterlaceMode != "bob50")
        config.transcodeDeinterlaceMode = "legacy";
    if (config.transcodeDeinterlaceMode == "bob50") config.transcodeFps = 50.0;
    // V10.8.240: manual legacy knobs are ignored on config load and API save.
    // The output FPS, selected resolution and video bitrate are authoritative.
    // This also migrates previously saved CPU/NVENC/Intel manual profiles.
    const auto automatic = dvbstreamer5::app::automaticTranscodeSettings(
        config.transcodeFps, config.transcodeVideoBitrate,
        config.transcodeResolution, config.transcodeVideoEncoder);
    config.intelPresetMode = toLower(root.get("intel_preset_mode", "auto").asString());
    if (config.intelPresetMode != "auto" &&
        config.intelPresetMode != "balanced" &&
        config.intelPresetMode != "quality")
        config.intelPresetMode = "auto";
    config.transcodePreset = automatic.preset;
    config.transcodeProfileMode = toLower(root.get("transcode_profile_mode", "auto").asString());
    if (config.transcodeProfileMode != "auto" &&
        config.transcodeProfileMode != "main" &&
        config.transcodeProfileMode != "high")
        config.transcodeProfileMode = "auto";
    config.transcodeProfile = automatic.profile;
    // SD H.264 receivers such as WISI Chameleon benefit from Main profile;
    // preserve Auto for other resolutions and non-H.264 codecs.
    if (config.transcodeVideoCodec == "h264" &&
        config.transcodeResolution == "720x576" &&
        config.transcodeProfileMode == "auto")
        config.transcodeProfile = "main";
    if (config.transcodeVideoCodec == "h264" &&
        config.transcodeProfileMode != "auto")
        config.transcodeProfile = config.transcodeProfileMode;
    config.transcodeLevel = automatic.level;
    config.transcodeGopFrames = automatic.gopFrames;
    config.transcodeBFrames = automatic.bFrames;
    config.transcodeRefFrames = automatic.refFrames;
    config.transcodeOpenGop = automatic.openGop;
    config.transcodeAqStrength = automatic.aqStrength;
    config.transcodeMultibitrateEnabled = root.get("transcode_multibitrate_enabled", false).asBool();
    config.hlsArchiveEnabled = root.get("hls_archive_enabled", false).asBool();
    config.hlsArchiveHours = std::clamp(root.get("hls_archive_hours", 24).asUInt(), 1u, 168u);
    config.hlsArchivePath = root.get("hls_archive_path", "/var/lib/dvbstreamer5/archive").asString();
    if (config.hlsArchivePath.empty() || config.hlsArchivePath.front() != '/') {
        config.hlsArchivePath = "/var/lib/dvbstreamer5/archive";
    }
    const int segmentDuration = root.get("hls_segment_duration", 0).asInt();
    const int segmentCount = root.get("hls_segment_count", 0).asInt();
    config.hlsSegmentDuration = segmentDuration > 0
        ? static_cast<std::uint32_t>(std::clamp(segmentDuration, 1, 10)) : 0U;
    config.hlsSegmentCount = segmentCount > 0
        ? static_cast<std::uint32_t>(std::clamp(segmentCount, 3, 30)) : 0U;
    config.hlsContainer = toLower(root.get("hls_container", "mpegts").asString());
    if (config.hlsContainer != "mpegts" && config.hlsContainer != "cmaf") config.hlsContainer = "mpegts";
    config.hlsEncryption = toLower(root.get("hls_encryption", "none").asString());
    if (config.hlsEncryption != "none" && config.hlsEncryption != "aes-128" && config.hlsEncryption != "sample-aes") config.hlsEncryption = "none";
    config.hlsEncryptionKeyUri = root.get("hls_encryption_key_uri", "key.bin").asString();
    config.hlsEncryptionKeyHex = root.get("hls_encryption_key_hex", "").asString();
    config.transcodeAudioCodec = root.get("transcode_audio_codec", "aac").asString();
    if (config.transcodeAudioCodec != "aac" && config.transcodeAudioCodec != "mp3" &&
        config.transcodeAudioCodec != "mp2" &&
        config.transcodeAudioCodec != "copy") {
        config.transcodeAudioCodec = "aac";
    }
    config.transcodeAudioBitrate = root.get("transcode_audio_bitrate", Json::UInt64(192000)).asUInt64();
    config.transcodeAudioBitrate = std::clamp<uint64_t>(config.transcodeAudioBitrate, 64000, 320000);
    if ((config.transcodeAudioCodec == "mp2" || config.transcodeAudioCodec == "mp3") &&
        config.transcodeAudioBitrate != 96000 && config.transcodeAudioBitrate != 128000 &&
        config.transcodeAudioBitrate != 160000 && config.transcodeAudioBitrate != 192000 &&
        config.transcodeAudioBitrate != 256000 && config.transcodeAudioBitrate != 320000) {
        config.transcodeAudioBitrate = 192000;
    }
    config.audioPid = root.get("audio_pid", 0).asUInt();
    config.inputAudioPid = root.get("input_audio_pid", 0).asUInt();
    if (config.inputAudioPid != 0 &&
        (config.inputAudioPid < 0x20U || config.inputAudioPid >= 0x1fffU))
        config.inputAudioPid = 0;
    config.videoPid = root.get("video_pid", 0).asUInt();
    config.serviceId = root.get("service_id", 1).asUInt();
    // input_service_id=0 means automatic PAT-based service detection.
    // Existing configurations that predate input_service_id keep their previous
    // explicit behaviour by inheriting service_id; newly created streams use 0.
    config.inputServiceId = root.isMember("input_service_id")
        ? root.get("input_service_id", 0).asUInt()
        : config.serviceId;
    config.serviceName = root.get("service_name", "").asString();
    config.serviceProvider = root.get("service_provider", "").asString();
    config.epgEnabled = root.get("epg_enabled", false).asBool();
    config.epgDays = std::clamp(root.get("epg_days", 3).asUInt(), 1u, 7u);
    config.epgEitOutput = root.get("epg_eit_output", false).asBool();
    config.dvbSubtitlesEnabled = root.get("dvb_subtitles_enabled", false).asBool();
    config.dvbSubtitlesTrack = root.get("dvb_subtitles_track", "auto").asString();
    if (config.dvbSubtitlesTrack != "auto" &&
        (config.dvbSubtitlesTrack.size() > 24U ||
         !std::regex_match(config.dvbSubtitlesTrack,
              std::regex(R"([0-9]{1,4}:[a-z]{3}:[0-9]{1,5})"))))
        config.dvbSubtitlesTrack = "auto";
    config.dvbSubtitlesLanguage = toLower(
        root.get("dvb_subtitles_language", "auto").asString());
    // Accept only a three-letter ISO 639-2 language code or the legacy
    // all-languages mode. Never let arbitrary config strings reach PSI parsing.
    if (config.dvbSubtitlesLanguage != "auto" &&
        (config.dvbSubtitlesLanguage.size() != 3U ||
         !std::all_of(config.dvbSubtitlesLanguage.begin(),
                      config.dvbSubtitlesLanguage.end(),
                      [](unsigned char c) { return c >= 'a' && c <= 'z'; }))) {
        config.dvbSubtitlesLanguage = "auto";
    }
    config.epgMode = root.get("epg_mode", "auto").asString();
    if (config.epgMode != "dvb" && config.epgMode != "xmltv")
        config.epgMode = "auto";
    config.xmltvSourceId = root.get("xmltv_source_id", "").asString().substr(0, 128);
    config.xmltvChannelId = root.get("xmltv_channel_id", "").asString().substr(0, 256);
    config.tvgId = root.get("tvg_id", "").asString().substr(0, 128);
    config.conditionalAccessClient = root.get("conditional_access_client", "").asString();
    if(root.isMember("hardware_ci_assignment")){
        const auto& v=root["hardware_ci_assignment"];
        config.hardwareCiAssignment=v.isString()&&(v.asString()=="inherit"||v.asString()=="manual"||v.asString()=="auto")?v.asString():"manual";
    }
    if(root.isMember("hardware_ci_priority")){
        const auto& v=root["hardware_ci_priority"];config.hardwareCiPriority=v.isInt()&&v.asInt()>=-1&&v.asInt()<=2?v.asInt():-1;
    }
    if(root.isMember("hardware_ci_wait_seconds")){
        const auto& v=root["hardware_ci_wait_seconds"];config.hardwareCiWaitSeconds=v.isInt()&&v.asInt()>=-1&&v.asInt()<=120?v.asInt():0;
    }
    if(root.isMember("hardware_ci_slot")){
        const auto& slot=root["hardware_ci_slot"];
        config.hardwareCiSlot=slot.isInt()&&slot.asInt()>=0&&slot.asInt()<=31?slot.asInt():-1;
    }
    if(root.isMember("hardware_ci_limit")){
        const auto& limit=root["hardware_ci_limit"];
        config.hardwareCiLimit=limit.isInt()&&limit.asInt()>=1&&limit.asInt()<=16?limit.asInt():0;
    }
    if(root.isMember("hardware_ci_device")){
        const auto& ci=root["hardware_ci_device"];
        config.hardwareCiDevice=ci.isInt()&&ci.asInt()>=-1&&ci.asInt()<=255?ci.asInt():-2;
    }
    const Json::Value& tileEcmPid = root["ca_ecm_pid"];
    if (tileEcmPid.isInt() && tileEcmPid.asInt() >= -1 && tileEcmPid.asInt() <= 8190)
        config.caEcmPidOverride = tileEcmPid.asInt();
    if (root.isMember("outputs") && root["outputs"].isArray() && root["outputs"].size() > 0) {
        const auto primary = StreamOutputConfig::fromJson(root["outputs"][0]);
        config.outputType = primary.outputType;
        config.outputMode = primary.outputMode;
        config.outputHost = primary.outputHost;
        config.outputPort = primary.outputPort;
        if (!primary.interfaceAddress.empty()) {
            config.interfaceAddress = primary.interfaceAddress;
        }
        config.srtOutputLatencyMs = primary.srtLatencyMs;
        config.srtOutputPassphrase = primary.srtPassphrase;
        config.srtOutputStreamId = primary.srtStreamId;
        config.srtOutputPbKeyLen = primary.srtPbKeyLen;
        for (Json::ArrayIndex i = 1; i < root["outputs"].size(); ++i) {
            config.additionalOutputs.push_back(StreamOutputConfig::fromJson(root["outputs"][i]));
        }
    } else if (root.isMember("additional_outputs") && root["additional_outputs"].isArray()) {
        for (const auto& item : root["additional_outputs"]) {
            config.additionalOutputs.push_back(StreamOutputConfig::fromJson(item));
        }
    }
    return config;
}

Json::Value StreamConfig::toJson() const {
    Json::Value root;
    root["id"] = id;
    root["name"] = name;
    root["input_uri"] = inputUri;
    root["backup_input_uri"] = backupInputUri;
    root["backup_input_type"] = backupInputType;
    root["backup_file_loop"] = backupFileLoop;
    root["output_type"] = outputType;
    root["output_mode"] = outputMode;
    root["output_host"] = outputHost;
    root["output_port"] = outputPort;
    root["interface_address"] = interfaceAddress;
    if (inputInterfaceAddressConfigured) {
        root["input_interface_address"] = inputInterfaceAddress;
    }
    root["input_mode"] = inputMode;
    root["srt_input_latency_ms"] = srtInputLatencyMs;
    root["srt_input_passphrase"] = srtInputPassphrase;
    root["srt_input_streamid"] = srtInputStreamId;
    root["srt_input_pbkeylen"] = srtInputPbKeyLen;
    root["srt_output_latency_ms"] = srtOutputLatencyMs;
    root["srt_output_passphrase"] = srtOutputPassphrase;
    root["srt_output_streamid"] = srtOutputStreamId;
    root["srt_output_pbkeylen"] = srtOutputPbKeyLen;
    root["hls_access_key_mode"] = hlsAccessKeyMode;
    root["hls_access_key_name"] = hlsAccessKeyName;
    root["hls_access_key_value"] = hlsAccessKeyValue;
    root["hls_user_agent"] = hlsUserAgent;
    root["stream_auth_mode"] = streamAuthMode;
    root["http_ts_input_jitter_enabled"] = httpTsInputJitterEnabled;
    root["ip_source_pcr_passthrough"] = ipSourcePcrPassthrough;
    root["dvb_source_pcr_pacing"] = dvbSourcePcrPacing;
    root["test_pattern"] = testPattern;
    root["activation_mode"] = activationMode == "ondemand" ? "ondemand" : "online";
    root["auto_start"] = autoStart;
    root["remap_enabled"] = remapEnabled;
    root["cbr"] = cbr;
    root["target_bitrate"] = Json::UInt64(targetBitrate);
    root["transcode_enabled"] = transcodeEnabled;
    root["transcode_resolution"] = transcodeResolution;
    root["transcode_video_codec"] = transcodeVideoCodec;
    root["transcode_video_encoder"] = transcodeVideoEncoder;
    root["transcode_video_decoder"] = transcodeVideoDecoder;
    root["transcode_video_bitrate"] = Json::UInt64(transcodeVideoBitrate);
    root["transcode_fps"] = transcodeFps;
    root["transcode_deinterlace"] = transcodeDeinterlace;
    root["transcode_deinterlace_mode"] = transcodeDeinterlaceMode;
    root["intel_preset_mode"] = intelPresetMode;
    root["transcode_preset"] = transcodePreset;
    root["transcode_profile_mode"] = transcodeProfileMode;
    root["transcode_profile"] = transcodeProfile;
    root["transcode_level"] = transcodeLevel;
    root["transcode_gop_frames"] = transcodeGopFrames;
    root["transcode_bframes"] = transcodeBFrames;
    root["transcode_ref_frames"] = transcodeRefFrames;
    root["transcode_open_gop"] = transcodeOpenGop;
    root["transcode_aq_strength"] = transcodeAqStrength;
    // Keep V200 aliases so a downgrade does not discard the closest NVENC
    // quality/profile choices.
    root["transcode_nvenc_preset"] =
        transcodePreset == "fastest" ? "p1" :
        transcodePreset == "fast" ? "p2" :
        transcodePreset == "quality" ? "p6" :
        transcodePreset == "best" ? "p7" : "p5";
    root["transcode_nvenc_profile"] = transcodeProfile;
    root["transcode_nvenc_aq_strength"] = transcodeAqStrength;
    root["transcode_multibitrate_enabled"] = transcodeMultibitrateEnabled;
    root["hls_archive_enabled"] = hlsArchiveEnabled;
    root["hls_archive_hours"] = hlsArchiveHours;
    root["hls_archive_path"] = hlsArchivePath;
    root["hls_segment_duration"] = hlsSegmentDuration;
    root["hls_segment_count"] = hlsSegmentCount;
    root["hls_container"] = hlsContainer;
    root["hls_encryption"] = hlsEncryption;
    root["hls_encryption_key_uri"] = hlsEncryptionKeyUri;
    root["hls_encryption_key_hex"] = hlsEncryptionKeyHex;
    root["transcode_audio_codec"] = transcodeAudioCodec;
    root["transcode_audio_bitrate"] = Json::UInt64(transcodeAudioBitrate);
    root["audio_pid"] = audioPid;
    root["input_audio_pid"] = inputAudioPid;
    root["video_pid"] = videoPid;
    root["input_service_id"] = inputServiceId;
    root["service_id"] = serviceId;
    root["service_name"] = serviceName;
    root["service_provider"] = serviceProvider;
    root["epg_enabled"] = epgEnabled;
    root["epg_days"] = std::clamp(epgDays, 1u, 7u);
    root["epg_eit_output"] = epgEitOutput;
    root["dvb_subtitles_enabled"] = dvbSubtitlesEnabled;
    root["dvb_subtitles_language"] = dvbSubtitlesLanguage;
    root["dvb_subtitles_track"] = dvbSubtitlesTrack;
    root["epg_mode"] = epgMode;
    root["xmltv_source_id"] = xmltvSourceId;
    root["xmltv_channel_id"] = xmltvChannelId;
    root["tvg_id"] = tvgId;
    root["conditional_access_client"] = conditionalAccessClient;
    root["hardware_ci_device"] = hardwareCiDevice;
    root["hardware_ci_limit"] = hardwareCiLimit;
    root["hardware_ci_slot"] = hardwareCiSlot;
    root["hardware_ci_assignment"] = hardwareCiAssignment;
    root["hardware_ci_priority"] = hardwareCiPriority;
    root["hardware_ci_wait_seconds"] = hardwareCiWaitSeconds;
    root["ca_ecm_pid"] = caEcmPidOverride;
    Json::Value extraOutputs(Json::arrayValue);
    for (const auto& output : additionalOutputs) {
        extraOutputs.append(output.toJson());
    }
    root["additional_outputs"] = extraOutputs;
    return root;
}

CamClientConfig CamClientConfig::fromJson(const Json::Value& root) {
    CamClientConfig config;
    config.id = root.get("id", "").asString();
    config.name = root.get("name", config.id).asString();
    config.maxServices = std::clamp(root.get("max_services", 10).asUInt(), 1u, 64u);
    config.backendId = root.get("backend_id", "newcamd").asString();
    if (config.backendId.empty() || config.backendId == "passthrough") config.backendId = "newcamd";
    Json::Value backend;
    if (camsettings::decode(root.get("backend_config", "{}"), backend)) {
        if (config.backendId=="newcamd" || config.backendId=="tsdecrypt") camsettings::aliases(backend);
        config.backendConfig = camsettings::encode(backend);
    } else {
        config.backendConfig = root["backend_config"].isString() ? root["backend_config"].asString() : "{}";
        if (config.backendConfig.empty()) config.backendConfig = "{}";
    }
    return config;
}

Json::Value CamClientConfig::toJson() const {
    Json::Value root;
    root["id"] = id;
    root["name"] = name.empty() ? id : name;
    root["max_services"] = std::clamp(maxServices, 1u, 64u);
    root["backend_id"] = backendId.empty() ? "newcamd" : backendId;
    root["backend_config"] = backendConfig.empty() ? "{}" : backendConfig;
    return root;
}
Json::Value XmltvSourceConfig::toJson() const {
    Json::Value result(Json::objectValue);
    result["id"] = id;
    result["name"] = name;
    result["url"] = url;
    result["enabled"] = enabled;
    result["refresh_time"] = refreshTime;
    result["refresh_period"] = refreshPeriod;
    result["refresh_weekday"] = refreshWeekday;
    return result;
}

XmltvSourceConfig XmltvSourceConfig::fromJson(const Json::Value& root) {
    XmltvSourceConfig result;
    result.id = root.get("id", "").asString().substr(0, 128);
    result.name = root.get("name", "").asString().substr(0, 128);
    result.url = root.get("url", "").asString().substr(0, 2048);
    result.enabled = root.get("enabled", true).asBool();
    result.refreshTime = root.get("refresh_time", "03:00").asString();
    result.refreshPeriod = root.get("refresh_period", "daily").asString();
    if (result.refreshPeriod != "weekly") result.refreshPeriod = "daily";
    result.refreshWeekday = std::clamp(root.get("refresh_weekday", 1).asInt(), 0, 6);
    if (result.refreshTime.size() != 5 || result.refreshTime[2] != ':' ||
        result.refreshTime.substr(0, 2).find_first_not_of("0123456789") != std::string::npos ||
        result.refreshTime.substr(3, 2).find_first_not_of("0123456789") != std::string::npos ||
        std::stoi(result.refreshTime.substr(0, 2)) > 23 ||
        std::stoi(result.refreshTime.substr(3, 2)) > 59) {
        result.refreshTime = "03:00";
    }
    return result;
}

Json::Value EpgUdpServiceConfig::toJson() const {
    Json::Value out(Json::objectValue);
    out["stream_id"] = streamId;
    out["xmltv_source_id"] = xmltvSourceId;
    out["xmltv_channel_id"] = xmltvChannelId;
    out["service_id"] = serviceId;
    out["transport_stream_id"] = transportStreamId;
    out["original_network_id"] = originalNetworkId;
    return out;
}
EpgUdpServiceConfig EpgUdpServiceConfig::fromJson(const Json::Value& root) {
    EpgUdpServiceConfig out;
    if (!root.isObject()) return out;
    out.streamId = root.get("stream_id", "").asString().substr(0, 128);
    out.xmltvSourceId = root.get("xmltv_source_id", "").asString().substr(0, 128);
    out.xmltvChannelId = root.get("xmltv_channel_id", "").asString().substr(0, 256);
    out.serviceId = std::clamp(root.get("service_id", 1).asUInt(), 1U, 65535U);
    out.transportStreamId = std::clamp(root.get("transport_stream_id", 1).asUInt(), 1U, 65535U);
    out.originalNetworkId = std::clamp(root.get("original_network_id", 1).asUInt(), 1U, 65535U);
    return out;
}
Json::Value EpgUdpOutputConfig::toJson() const {
    Json::Value out(Json::objectValue);
    out["id"] = id;
    out["name"] = name;
    out["enabled"] = enabled;
    out["auto_start"] = autoStart;
    out["output_host"] = outputHost;
    out["output_port"] = outputPort;
    out["interface_address"] = interfaceAddress;
    out["mode"] = mode;
    out["bitrate_kbps"] = bitrateKbps;
    Json::Value arr(Json::arrayValue);
    for (const auto& item : services) arr.append(item.toJson());
    out["services"] = arr;
    return out;
}
EpgUdpOutputConfig EpgUdpOutputConfig::fromJson(const Json::Value& root) {
    EpgUdpOutputConfig out;
    if (!root.isObject()) return out;
    out.id = root.get("id", "").asString().substr(0, 64);
    out.name = root.get("name", "").asString().substr(0, 128);
    out.enabled = root.get("enabled", false).asBool();
    // Legacy enabled=true implies autostart until the operator explicitly
    // changes the new checkbox; the flags are independent thereafter.
    out.autoStart = root.get("auto_start", root.get("enabled", false)).asBool();
    out.outputHost = root.get("output_host", "239.255.40.1").asString().substr(0, 255);
    out.outputPort = std::clamp(root.get("output_port", 5002).asInt(), 1, 65535);
    out.interfaceAddress = root.get("interface_address", "").asString().substr(0, 128);
    out.mode = root.get("mode", "actual").asString() == "barker" ? "barker" : "actual";
    // WISI CBR UDP input must not see zero traffic between EIT sections.
    out.bitrateKbps = std::clamp(root.get("bitrate_kbps", 3000).asInt(), 512, 12000);
    const Json::Value& services = root["services"];
    if (services.isArray()) {
        for (const auto& item : services) {
            if (out.services.size() >= 64) break;
            const auto service = EpgUdpServiceConfig::fromJson(item);
            if (!service.streamId.empty() ||
                (!service.xmltvSourceId.empty() && !service.xmltvChannelId.empty()))
                out.services.push_back(service);
        }
    }
    return out;
}

Json::Value StreamRestartSchedule::toJson() const {
    Json::Value result(Json::objectValue);
    result["enabled"] = enabled;
    Json::Value days(Json::arrayValue);
    for (int day : weekdays) days.append(day);
    result["weekdays"] = days;
    Json::Value selectedHours(Json::arrayValue);
    for (int hour : hours) selectedHours.append(hour);
    result["hours"] = selectedHours;
    result["minute"] = minute;
    return result;
}

StreamRestartSchedule StreamRestartSchedule::fromJson(const Json::Value& root) {
    StreamRestartSchedule schedule;
    if (!root.isObject()) return schedule;
    schedule.enabled = root.get("enabled", false).asBool();
    if (root.isMember("weekdays")) {
        schedule.weekdays.clear();
        if (root["weekdays"].isArray()) {
            std::set<int> unique;
            for (const auto& value : root["weekdays"]) {
                if (value.isInt() && value.asInt() >= 1 && value.asInt() <= 7)
                    unique.insert(value.asInt());
            }
            schedule.weekdays.assign(unique.begin(), unique.end());
        }
    }
    if (root.isMember("hours")) {
        schedule.hours.clear();
        if (root["hours"].isArray()) {
            std::set<int> unique;
            for (const auto& value : root["hours"]) {
                if (value.isInt() && value.asInt() >= 0 && value.asInt() <= 23)
                    unique.insert(value.asInt());
            }
            schedule.hours.assign(unique.begin(), unique.end());
        }
    }
    schedule.minute = std::clamp(root.get("minute", 0).asInt(), 0, 59);
    if (schedule.weekdays.empty() || schedule.hours.empty()) schedule.enabled = false;
    return schedule;
}

Json::Value AppConfig::toJson() const {
    Json::Value root;
    root["login"] = login;
    root["password"] = password;
    root["server_name"] = serverName;
    root["http_port"] = httpPort;
    root["trust_local_proxy_real_ip"] = trustLocalProxyRealIp;
    root["language"] = language;
    root["stream_auth_backend_enabled"] = streamAuthBackendEnabled;
    root["stream_auth_backend_url"] = streamAuthBackendUrl;
    root["stream_auth_backend_timeout_ms"] = streamAuthBackendTimeoutMs;
    root["stream_auth_recheck_minutes"] = streamAuthRecheckMinutes;
    root["stream_auth_end_url"] = streamAuthEndUrl;
    root["stream_auth_api_key_sha256"] = streamAuthApiKeySha256;
    root["stream_auth_api_allowed_ips"] = streamAuthApiAllowedIps;
    root["telegram_token"] = telegramToken;
    root["telegram_chat_id"] = telegramChatId;
    root["srt_vps_vds_optimization"] = srtVpsVdsOptimization;
    root["restart_schedule"] = restartSchedule.toJson();
    // Ticker overlays are saved in ticker-overlays.json, not the main config.
    Json::Value udpFilterInterfaces(Json::arrayValue);
    for (const auto& address : udpInputFilterInterfaces) {
        if (!address.empty()) udpFilterInterfaces.append(address);
    }
    root["udp_input_filter_interfaces"] = udpFilterInterfaces;
    Json::Value camClientsJson(Json::arrayValue);
    for (const auto& client : camClients) camClientsJson.append(client.toJson());
    root["cam_clients"] = camClientsJson;
    Json::Value list(Json::arrayValue);
    for (const auto& stream : streams) {
        list.append(stream.toJson());
    }
    root["streams"] = list;
    Json::Value mptsList(Json::arrayValue);
    for (const auto& output : mptsOutputs) mptsList.append(output.toJson());
    root["mpts_outputs"] = mptsList;
    Json::Value xmltvList(Json::arrayValue);
    for (const auto& source : xmltvSources) xmltvList.append(source.toJson());
    root["xmltv_sources"] = xmltvList;
    Json::Value epgUdpList(Json::arrayValue);
    for (const auto& output : epgUdpOutputs) epgUdpList.append(output.toJson());
    root["epg_udp_outputs"] = epgUdpList;
    return root;
}

AppConfig AppConfig::fromJson(const Json::Value& root) {
    AppConfig config;
    config.login = root.get("login", "admin").asString();
    config.password = root.get("password", "admin").asString();
    config.serverName = root.get("server_name", "DVBStreamer5").asString();
    config.httpPort = root.get("http_port", 9000).asInt();
    config.trustLocalProxyRealIp = root.get("trust_local_proxy_real_ip", false).asBool();
    config.language = root.get("language", "en").asString();
    config.streamAuthBackendEnabled = root.get("stream_auth_backend_enabled", false).asBool();
    config.streamAuthBackendUrl = root.get("stream_auth_backend_url", "").asString();
    config.streamAuthBackendTimeoutMs = std::clamp(
        root.get("stream_auth_backend_timeout_ms", 1200).asInt(), 100, 3000);
    config.streamAuthRecheckMinutes = std::clamp(
        root.get("stream_auth_recheck_minutes", 5).asInt(), 1, 60);
    config.streamAuthEndUrl = root.get("stream_auth_end_url", "").asString();
    config.streamAuthApiKeySha256 =
        root.get("stream_auth_api_key_sha256", "").asString();
    config.streamAuthApiAllowedIps =
        root.get("stream_auth_api_allowed_ips", "127.0.0.1,::1").asString();
    if (config.language != "ru" && config.language != "en" && config.language != "hr") {
        config.language = "en";
    }
    config.telegramToken = root.get("telegram_token", "").asString();
    config.telegramChatId = root.get("telegram_chat_id", "").asString();
    config.srtVpsVdsOptimization = root.get("srt_vps_vds_optimization", false).asBool();
    config.restartSchedule = StreamRestartSchedule::fromJson(root["restart_schedule"]);
    if (root["ticker_overlays"].isArray()) {
        std::string tickerError;
        if (dvbstreamer5::media::ticker::TickerOverlay::validate(root["ticker_overlays"], tickerError))
            config.tickerOverlays = root["ticker_overlays"];
        else std::cerr << "TICKER config ignored: " << tickerError << std::endl;
    }
    if (root.isMember("udp_input_filter_interfaces") && root["udp_input_filter_interfaces"].isArray()) {
        std::set<std::string> uniqueAddresses;
        for (const auto& item : root["udp_input_filter_interfaces"]) {
            if (!item.isString()) continue;
            const std::string address = item.asString();
            if (!address.empty() && uniqueAddresses.insert(address).second) {
                config.udpInputFilterInterfaces.push_back(address);
            }
        }
    }
    if (root.isMember("cam_clients") && root["cam_clients"].isArray()) {
        for (const auto& item : root["cam_clients"]) config.camClients.push_back(CamClientConfig::fromJson(item));
    }
    if (root.isMember("streams") && root["streams"].isArray()) {
        for (const auto& item : root["streams"]) {
            auto stream = StreamConfig::fromJson(item);
            stream.srtVpsVdsOptimization = config.srtVpsVdsOptimization;
            config.streams.push_back(std::move(stream));
        }
    }
    if (root.isMember("xmltv_sources") && root["xmltv_sources"].isArray()) {
        std::set<std::string> ids;
        for (const auto& item : root["xmltv_sources"]) {
            if (!item.isObject() || config.xmltvSources.size() >= 32) break;
            auto source = XmltvSourceConfig::fromJson(item);
            if (!source.id.empty() && ids.insert(source.id).second)
                config.xmltvSources.push_back(std::move(source));
        }
    }
    if (root["epg_udp_outputs"].isArray()) {
        std::set<std::string> seen;
        for (const auto& item : root["epg_udp_outputs"]) {
            if (!item.isObject() || config.epgUdpOutputs.size() >= 8) break;
            auto output = EpgUdpOutputConfig::fromJson(item);
            // On application startup only autostart controls EPG activation.
            // Manual Start/Stop must not alter behavior after a restart.
            output.enabled = output.autoStart;
            if (!output.id.empty() && seen.insert(output.id).second)
                config.epgUdpOutputs.push_back(std::move(output));
        }
    }
    if (root.isMember("mpts_outputs") && root["mpts_outputs"].isArray()) {
        std::set<std::string> seen;
        for (const auto& item : root["mpts_outputs"]) {
            auto output = MptsOutputConfig::fromJson(item);
            if (!output.id.empty() && !output.services.empty() && seen.insert(output.id).second) {
                config.mptsOutputs.push_back(std::move(output));
            }
        }
    }
    return config;
}

ConfigManager::ConfigManager() {
    const char* configuredDir = std::getenv("DVBSTREAMER5_CONFIG_DIR");
    if (configuredDir && *configuredDir) {
        std::filesystem::path dir(configuredDir);
        if (!dir.is_absolute()) {
            std::cerr << "DVBSTREAMER5_CONFIG_DIR must be an absolute path: "
                      << configuredDir << std::endl;
            dir = std::filesystem::current_path();
        }
        configPath = dir / "dvbstreamer5-config.json";
    } else {
        configPath = std::filesystem::current_path() / "dvbstreamer5-config.json";
    }
}

Json::Value SubscriberConfig::toJson() const {
    Json::Value root;
    root["name"] = name;
    root["primary_ip"] = primaryIp;
    root["backup_ip"] = backupIp;
    root["added_at"] = addedAt;
    root["enabled"] = enabled;
    Json::Value streams(Json::arrayValue);
    for (const auto& id : streamIds) streams.append(id);
    root["stream_ids"] = streams;
    return root;
}

SubscriberConfig SubscriberConfig::fromJson(const Json::Value& root) {
    SubscriberConfig subscriber;
    subscriber.name = root.get("name", "").asString();
    subscriber.primaryIp = root.get("primary_ip", "").asString();
    subscriber.backupIp = root.get("backup_ip", "").asString();
    subscriber.addedAt = root.get("added_at", "").asString();
    subscriber.enabled = root.get("enabled", true).asBool();
    if (root["stream_ids"].isArray()) {
        for (const auto& id : root["stream_ids"]) {
            subscriber.streamIds.push_back(id.asString());
        }
    }
    return subscriber;
}

Json::Value SubscriberListConfig::toJson() const {
    Json::Value root;
    root["filtering_enabled"] = filteringEnabled;
    Json::Value list(Json::arrayValue);
    for (const auto& subscriber : subscribers) {
        list.append(subscriber.toJson());
    }
    root["subscribers"] = list;
    Json::Value blocked(Json::arrayValue);
    for (const auto& ip : blockedIps) blocked.append(ip);
    root["blocked_ips"] = blocked;
    return root;
}

SubscriberListConfig SubscriberListConfig::fromJson(const Json::Value& root) {
    SubscriberListConfig config;
    config.filteringEnabled = root.get("filtering_enabled", false).asBool();
    if (root["subscribers"].isArray()) {
        for (const auto& item : root["subscribers"]) {
            config.subscribers.push_back(SubscriberConfig::fromJson(item));
        }
    }
    if (root["blocked_ips"].isArray()) {
        for (const auto& item : root["blocked_ips"]) {
            const std::string ip = normalizeIpAddress(item.asString());
            if (!ip.empty() && std::find(config.blockedIps.begin(), config.blockedIps.end(), ip) == config.blockedIps.end()) {
                config.blockedIps.push_back(ip);
            }
        }
    }
    return config;
}

bool ConfigManager::load() {
    loadHardwareCiPolicy();
    loadBroadcastGraphics();
    if (!std::filesystem::exists(configPath)) {
        std::cerr << "Config file not found, creating default configuration: " << configPath << std::endl;
        AppConfig defaultConfig;
        {
            std::lock_guard<std::mutex> lock(fileMutex);
            config = defaultConfig;
        }
        if (!save()) return false;
        return loadSubscribers();
    }

    bool migratePlaintextPassword = false;
    {
        std::lock_guard<std::mutex> lock(fileMutex);
        std::ifstream input(configPath);
        if (!input.is_open()) {
            return false;
        }
        Json::Value root;
        Json::CharReaderBuilder readerBuilder;
        std::string errs;
        bool ok = Json::parseFromStream(readerBuilder, input, &root, &errs);
        if (!ok) {
            std::cerr << "Failed to parse config: " << errs << std::endl;
            return false;
        }

        const std::string storedPassword = root.get("password", "admin").asString();
        std::string runtimePassword;
        if (!decryptUiPassword(configPath, storedPassword, runtimePassword)) {
            return false;
        }
        root["password"] = runtimePassword;
        migratePlaintextPassword = storedPassword.rfind(kUiPasswordPrefix, 0) != 0;
        config = AppConfig::fromJson(root);
        // Dedicated file is authoritative. Legacy inline configuration is
        // used only when the dedicated file is absent (migration below).
        const auto tickerPath = configPath.parent_path() / "ticker-overlays.json";
        if (std::filesystem::exists(tickerPath)) {
            std::ifstream tickerInput(tickerPath);
            Json::Value tickerRoot;
            std::string tickerParseError;
            if (!tickerInput ||
                !Json::parseFromStream(readerBuilder,tickerInput,&tickerRoot,&tickerParseError) ||
                !tickerRoot.isObject() || !tickerRoot["entries"].isArray()) {
                std::cerr << "TICKER CONFIG read failed file=" << tickerPath
                          << " error=" << tickerParseError
                          << " action=disable-ticker-only (streams preserved)" << std::endl;
                config.tickerOverlays = Json::Value(Json::arrayValue);
            } else {
                std::string validationError;
                if (!dvbstreamer5::media::ticker::TickerOverlay::validate(
                        tickerRoot["entries"],validationError)) {
                    std::cerr << "TICKER CONFIG validation failed: " << validationError
                              << " action=disable-ticker-only (streams preserved)" << std::endl;
                    config.tickerOverlays = Json::Value(Json::arrayValue);
                } else {
                    config.tickerOverlays = tickerRoot["entries"];
                    std::cerr << "TICKER CONFIG loaded file=" << tickerPath
                              << " entries=" << config.tickerOverlays.size() << std::endl;
                }
            }
        }
        dvbstreamer5::media::ticker::TickerOverlay::instance().configure(config.tickerOverlays);
    }

    // One-time migration of V320/V321 inline ticker entries. Do not remove
    // legacy settings until the separate file has been safely written.
    if (!config.tickerOverlays.empty() &&
        !std::filesystem::exists(configPath.parent_path() / "ticker-overlays.json")) {
        std::string tickerError;
        if (!saveTickerOverlays(config.tickerOverlays,tickerError)) {
            std::cerr << "TICKER CONFIG migration failed: " << tickerError << std::endl;
            return false;
        }
        std::cerr << "TICKER CONFIG migrated to ticker-overlays.json" << std::endl;
    }

    // Transparently migrate older plaintext configurations on the first load.
    // Authentication continues to use the plaintext password only in memory.
    if (migratePlaintextPassword) {
        if (!save()) return false;
        std::cerr << "UI password storage migrated to AES-256-GCM; key="
                  << uiPasswordKeyPath(configPath) << " mode=0600" << std::endl;
    }
    return loadSubscribers();
}

bool ConfigManager::loadSubscribers() {
    const auto path = subscriberConfigPath(configPath);
    if (!std::filesystem::exists(path)) {
        subscribers = SubscriberListConfig{};
        return saveSubscribers();
    }
    std::lock_guard<std::mutex> lock(fileMutex);
    std::ifstream input(path);
    if (!input.is_open()) return false;
    Json::Value root;
    Json::CharReaderBuilder readerBuilder;
    std::string errs;
    if (!Json::parseFromStream(readerBuilder, input, &root, &errs)) {
        std::cerr << "Failed to parse subscribers config: " << errs << std::endl;
        return false;
    }
    subscribers = SubscriberListConfig::fromJson(root);
    return true;
}

namespace {

bool writeJsonAtomic(const std::filesystem::path& path,
                     const Json::Value& value,
                     std::string& error) {
    Json::StreamWriterBuilder writer;
    writer["indentation"] = "  ";
    const std::string payload = Json::writeString(writer, value);

    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    if (ec) {
        error = "cannot create config directory: " + ec.message();
        return false;
    }

    std::string tempTemplate = path.string() + ".tmp.XXXXXX";
    std::vector<char> tempName(tempTemplate.begin(), tempTemplate.end());
    tempName.push_back('\0');

    const int fd = ::mkstemp(tempName.data());
    if (fd < 0) {
        error = "cannot create temporary config file: " + std::string(std::strerror(errno));
        return false;
    }

    const std::string tempPath(tempName.data());
    bool ok = true;
    std::size_t offset = 0;
    while (offset < payload.size()) {
        const ssize_t written = ::write(fd, payload.data() + offset, payload.size() - offset);
        if (written < 0) {
            if (errno == EINTR) continue;
            error = "cannot write temporary config file: " + std::string(std::strerror(errno));
            ok = false;
            break;
        }
        offset += static_cast<std::size_t>(written);
    }

    if (ok && ::fsync(fd) != 0) {
        error = "cannot fsync temporary config file: " + std::string(std::strerror(errno));
        ok = false;
    }
    if (ok && ::fchmod(fd, S_IRUSR | S_IWUSR) != 0) {
        error = "cannot chmod temporary config file: " + std::string(std::strerror(errno));
        ok = false;
    }
    if (::close(fd) != 0 && ok) {
        error = "cannot close temporary config file: " + std::string(std::strerror(errno));
        ok = false;
    }

    if (!ok) {
        ::unlink(tempPath.c_str());
        return false;
    }

    if (::rename(tempPath.c_str(), path.c_str()) != 0) {
        error = "cannot replace config file atomically: " + std::string(std::strerror(errno));
        ::unlink(tempPath.c_str());
        return false;
    }

    const int dirfd = ::open(path.parent_path().c_str(), O_RDONLY | O_DIRECTORY);
    if (dirfd >= 0) {
        if (::fsync(dirfd) != 0) {
            error = "cannot fsync config directory: " + std::string(std::strerror(errno));
            ::close(dirfd);
            return false;
        }
        ::close(dirfd);
    }
    return true;
}

} // namespace

bool ConfigManager::save() {
    std::lock_guard<std::mutex> lock(fileMutex);

    Json::Value root = config.toJson();
    std::string encryptedPassword;
    if (!encryptUiPassword(configPath, config.password, encryptedPassword)) {
        std::cerr << "Unable to encrypt UI password; configuration was not written" << std::endl;
        return false;
    }
    root["password"] = encryptedPassword;

    std::string error;
    if (!writeJsonAtomic(configPath, root, error)) {
        std::cerr << "Unable to write config file " << configPath << ": "
                  << error << std::endl;
        return false;
    }
    std::string firewallError;
    if (!dvbstreamer5::network::UdpInputFirewall::apply(config, firewallError)) {
        // Configuration remains valid; packet filtering deliberately fails open.
        std::cerr << "UDP INPUT FILTER rebuild failed (fail-open): "
                  << firewallError << std::endl;
    }
    return true;
}

bool ConfigManager::savedCamClientsSnapshot(Json::Value& clients) {
    std::lock_guard<std::mutex> lock(fileMutex);
    // Read the committed configuration, not runtime reader inventory.
    // A missing/unreadable file must never look like an empty client list.
    std::ifstream input(configPath);
    if (!input) return false;
    Json::CharReaderBuilder reader;
    reader["failIfExtra"] = true;
    reader["rejectDupKeys"] = true;
    Json::Value root;
    std::string errors;
    if (!Json::parseFromStream(reader,input,&root,&errors)) return false;
    Json::Value raw;
    if (!camsettings::savedClients(root,raw)) return false;
    Json::Value normalized(Json::arrayValue);
    try {
        for (const auto& item : raw)
            normalized.append(CamClientConfig::fromJson(item).toJson());
    } catch (const std::exception&) {
        return false;
    }
    clients=std::move(normalized);
    return true;
}

Json::Value ConfigManager::tickerOverlaysSnapshot() {
    std::lock_guard<std::mutex> lock(fileMutex);
    return config.tickerOverlays;
}

bool ConfigManager::saveTickerOverlays(const Json::Value& entries, std::string& error) {
    if (!dvbstreamer5::media::ticker::TickerOverlay::validate(entries,error))
        return false;
    Json::Value file(Json::objectValue);
    file["version"] = 1;
    file["entries"] = entries;
    const auto target = configPath.parent_path() / "ticker-overlays.json";
    {
        std::lock_guard<std::mutex> lock(fileMutex);
        if (!writeJsonAtomic(target,file,error)) {
            std::cerr << "TICKER CONFIG write failed file=" << target
                      << " error=" << error << std::endl;
            return false;
        }
        config.tickerOverlays = entries;
    }
    std::cerr << "TICKER CONFIG saved file=" << target
              << " entries=" << entries.size() << std::endl;
    return true;
}

void ConfigManager::loadHardwareCiPolicy(){
    using namespace dvbstreamer5::media::hardware_ci;
    std::lock_guard<std::mutex> lock(fileMutex);
    if(hardwareCiLoaded_)return;
    hardwareCiLoaded_=true;
    const auto path=configPath.parent_path()/"hardware-ci-slots.json";
    std::error_code ec;
    hardwareCiSavedPresent_=std::filesystem::exists(path,ec);
    SlotPolicies prepared;
    if(ec||hardwareCiSavedPresent_){
        Json::Value root;std::string error;
        auto size=std::filesystem::file_size(path,ec);
        Json::CharReaderBuilder reader;reader["rejectDupKeys"]=true;reader["failIfExtra"]=true;
        std::ifstream input(path);
        if(ec||size>65536||!input||!Json::parseFromStream(reader,input,&root,&error)||
           !root.isObject()||root.size()!=2||!root["version"].isInt()||root["version"].asInt()!=1||
           !parseSlotPolicies(root["entries"],prepared,error)){
            hardwareCiValid_=false;prepared.clear();
            std::cerr<<"Hardware CI policy invalid; automatic routes and MMI disabled: "<<error<<std::endl;
        }else hardwareCiSaved_=root["entries"];
    }
    hardwareCiStartup_=hardwareCiSaved_;hardwareCiStartupPresent_=hardwareCiSavedPresent_;
    CentralSlotPolicy::instance().initialize(std::move(prepared),hardwareCiValid_);
}
Json::Value ConfigManager::hardwareCiPolicySnapshot(){
    std::lock_guard<std::mutex> lock(fileMutex);
    Json::Value v(Json::objectValue);
    v["entries"]=hardwareCiSaved_;v["startup_entries"]=hardwareCiStartup_;
    v["startup_valid"]=hardwareCiValid_;v["saved_present"]=hardwareCiSavedPresent_;
    v["restart_required"]=!hardwareCiValid_||hardwareCiStartupPresent_!=hardwareCiSavedPresent_||hardwareCiStartup_!=hardwareCiSaved_;
    return v;
}
bool ConfigManager::saveHardwareCiPolicy(const Json::Value& entries,const Json::Value& expected,std::string& error){
    using namespace dvbstreamer5::media::hardware_ci;
    SlotPolicies prepared;
    if(!parseSlotPolicies(entries,prepared,error))return false;
    std::lock_guard<std::mutex> lock(fileMutex);
    if(expected!=hardwareCiSaved_){error="Configuration changed; reload before saving";return false;}
    Json::Value root(Json::objectValue);root["version"]=1;root["entries"]=entries;
    if(!writeJsonAtomic(configPath.parent_path()/"hardware-ci-slots.json",root,error))return false;
    hardwareCiSaved_=entries;hardwareCiSavedPresent_=true;
    return true;
}
void ConfigManager::loadBroadcastGraphics() {
    std::lock_guard<std::mutex> lock(fileMutex);
    using dvbstreamer5::media::graphics::Overlay;
    auto path=configPath.parent_path()/"broadcast-graphics.json";
    Json::Value root;
    Overlay::Entries prepared;
    std::string error;
    std::error_code ec;
    const auto size=std::filesystem::file_size(path,ec);
    if(!ec&&size<=16U*1024U*1024U){
        std::ifstream input(path);
        Json::CharReaderBuilder reader;
        if(input&&Json::parseFromStream(reader,input,&root,&error)&&
           root.isObject()&&Overlay::prepare(root["entries"],prepared,error)){
            broadcastGraphics_=root["entries"];
            Overlay::instance().apply(std::move(prepared));
            return;
        }
        std::cerr<<"GRAPHICS CONFIG invalid: "<<error<<std::endl;
    }
    broadcastGraphics_=Json::Value(Json::arrayValue);
    Overlay::instance().apply({});
}
Json::Value ConfigManager::broadcastGraphicsSnapshot(){
    std::lock_guard<std::mutex> lock(fileMutex);
    return broadcastGraphics_;
}
bool ConfigManager::saveBroadcastGraphics(const Json::Value& entry,std::string& error){
    using dvbstreamer5::media::graphics::Overlay;
    std::lock_guard<std::mutex> lock(fileMutex);
    if(!entry.isObject()||!entry["stream_id"].isString()){error="Invalid stream";return false;}
    const auto id=entry["stream_id"].asString();
    if(std::none_of(config.streams.begin(),config.streams.end(),[&](const auto& s){
        return s.id==id&&s.transcodeEnabled&&s.transcodeVideoCodec!="copy"&&s.transcodeVideoDecoder!="nvidia_hw";
    })){error="Select video transcoding with an I420-capable decoder (not video copy or explicit NVIDIA HW)";return false;}
    Json::Value next(Json::arrayValue);
    for(const auto& old:broadcastGraphics_)if(old["stream_id"].asString()!=id)next.append(old);
    next.append(entry);
    Overlay::Entries prepared;
    if(!Overlay::prepare(next,prepared,error))return false;
    Json::Value root(Json::objectValue);root["version"]=1;root["entries"]=next;
    Json::StreamWriterBuilder compact;compact["indentation"]="";
    if(Json::writeString(compact,root).size()>15U*1024U*1024U){error="Graphics config too large";return false;}
    if(!writeJsonAtomic(configPath.parent_path()/"broadcast-graphics.json",root,error))return false;
    broadcastGraphics_=std::move(next);
    Overlay::instance().apply(std::move(prepared));
    return true;
}
bool ConfigManager::saveSubscribers() {
    std::lock_guard<std::mutex> lock(fileMutex);
    std::string error;
    if (!writeJsonAtomic(subscriberConfigPath(configPath), subscribers.toJson(), error)) {
        std::cerr << "Unable to write subscribers config: " << error << std::endl;
        return false;
    }
    return true;
}
