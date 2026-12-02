#pragma once
#include <algorithm>
#include <chrono>
#include <string>

namespace dvbstreamer5::media::transcode {
// V658: default for copied video with native audio transcoding.
// A per-stream exclusion takes precedence over the legacy opt-in.
// The global opt-out restores V656 unless a legacy selector matches.
inline bool copyAudioMuxEnabled(const std::string& streamId,
                                const std::string& videoCodec,
                                const std::string& audioCodec,
                                const char* disableDefault,
                                const char* excluded,
                                const char* selected) noexcept {
    if (videoCodec != "copy" ||
        (audioCodec != "mp3" && audioCodec != "mp2" && audioCodec != "aac"))
        return false;
    if (excluded && *excluded && streamId == excluded) return false;
    const bool disabled = disableDefault && disableDefault[0] == '1' &&
        disableDefault[1] == '\0';
    return !disabled || (selected && *selected && streamId == selected);
}
struct CopyAudioMuxDecision {
    bool ready = false;
    bool fallback = false;
    bool timedWait = false;
    std::chrono::steady_clock::time_point deadline{};
};
// Normal 150-ms envelope. Preserve the legacy 500-ms ceiling, but only
// use its escape hatch after actual audio-producer inactivity. Both clocks
// are steady-clock times; never modify media PTS/DTS or fabricate samples.
inline CopyAudioMuxDecision copyAudioMuxDecision(
    bool withinPreferred, bool withinLegacyHard,
    std::chrono::steady_clock::time_point queuedAt,
    std::chrono::steady_clock::time_point audioProducedAt,
    std::chrono::steady_clock::time_point now) noexcept {
    using namespace std::chrono;
    if (withinPreferred) return {true, false, false, {}};
    if (!withinLegacyHard) return {};
    if (audioProducedAt.time_since_epoch().count() == 0)
        audioProducedAt = queuedAt;
    const auto deadline = (std::max)(queuedAt + milliseconds(350),
                                      audioProducedAt + milliseconds(500));
    if (now >= deadline) return {true, true, false, {}};
    return {false, false, true, deadline};
}
} // namespace dvbstreamer5::media::transcode
