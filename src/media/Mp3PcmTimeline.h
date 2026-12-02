#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>

namespace dvbstreamer5::media::transcode {
// LAME buffers PCM. Map complete MPEG audio frames to submitted PCM positions,
// never to the newest input PTS at the time delayed bytes are returned.
// Correct forward gaps >=50 ms; do not invent PCM or force backwards PTS.
class Mp3PcmTimeline {
public:
    static constexpr std::uint64_t kMask = (1ULL << 33U) - 1ULL;
    static constexpr std::uint64_t kFrameSamples = 1152;
    static constexpr std::uint64_t kFrameTicks = 2160;
    struct Group { std::size_t count; std::uint64_t pts; bool valid; };
    bool submit(std::size_t samples, std::uint64_t pts, bool valid) {
        lastCorrection_ = 0;
        if (samples == 0) return true;
        if (valid) {
            pts &= kMask;
            if (anchors_.empty()) {
                anchors_.push_back({submitted_, pts});
            } else {
                const auto expected = at(anchors_.back(), submitted_);
                const auto forward = (pts - expected) & kMask;
                if (forward >= 4500ULL && forward < (1ULL << 32U)) {
                    if (anchors_.size() >= 4096) return false;
                    anchors_.push_back({submitted_, pts});
                    lastCorrection_ = forward;
                    ++corrections_;
                }
            }
        }
        submitted_ += samples;
        return true;
    }
    Group take(std::size_t maximum) {
        if (maximum == 0) return {0, 0, false};
        while (anchors_.size() > 1 && anchors_[1].sample <= emitted_)
            anchors_.pop_front();
        const bool valid = !anchors_.empty() && anchors_.front().sample <= emitted_;
        const auto pts = valid ? at(anchors_.front(), emitted_) : 0ULL;
        std::size_t count = maximum;
        const std::size_t next = valid ? 1 : 0;
        if (anchors_.size() > next) {
            const auto delta = anchors_[next].sample - emitted_;
            const auto until = (delta + kFrameSamples - 1) / kFrameSamples;
            count = static_cast<std::size_t>(std::min<std::uint64_t>(count, until));
        }
        emitted_ += static_cast<std::uint64_t>(count) * kFrameSamples;
        return {count, pts, valid};
    }
    std::uint64_t lastCorrection() const noexcept { return lastCorrection_; }
    std::uint64_t corrections() const noexcept { return corrections_; }
private:
    struct Anchor { std::uint64_t sample, pts; };
    static std::uint64_t at(const Anchor& a, std::uint64_t sample) noexcept {
        // 48 kHz stereo PCM: 90000/48000 = 15/8 ticks per sample/channel.
        return (a.pts + (sample - a.sample) * 15ULL / 8ULL) & kMask;
    }
    std::deque<Anchor> anchors_;
    std::uint64_t submitted_ = 0, emitted_ = 0;
    std::uint64_t lastCorrection_ = 0, corrections_ = 0;
};
} // namespace dvbstreamer5::media::transcode
