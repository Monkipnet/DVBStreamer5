#include "media/Mp3PcmTimeline.h"
#include <cstdlib>
#include <iostream>
using dvbstreamer5::media::transcode::Mp3PcmTimeline;
static void require(bool ok, const char* message) {
    if (!ok) { std::cerr << message << '\n'; std::exit(1); }
}
int main() {
    Mp3PcmTimeline clock;
    const auto base = Mp3PcmTimeline::kMask - 1000;
    require(clock.submit(1152 * 16, base, true), "prime PCM");
    auto g = clock.take(2);
    require(g.valid && g.count == 2 && g.pts == base, "first buffered frames");
    const auto expected = (base + 16 * 2160ULL) & Mp3PcmTimeline::kMask;
    const auto resumed = (expected + 270000ULL) & Mp3PcmTimeline::kMask;
    require(clock.submit(1152 * 4, resumed, true), "resume after 3s forward gap");
    require(clock.corrections() == 1 && clock.lastCorrection() == 270000ULL, "gap correction");
    g = clock.take(18);
    require(g.count == 14 && g.valid && g.pts == ((base + 4320ULL) & Mp3PcmTimeline::kMask), "old delayed frames keep old PTS across wrap");
    g = clock.take(4);
    require(g.count == 4 && g.pts == resumed, "split PES at resumed PCM position");
    require(clock.submit(1152, 0, false), "missing PTS");
    g = clock.take(1);
    require(g.valid && g.pts == ((resumed + 4 * 2160ULL) & Mp3PcmTimeline::kMask), "continue clock without PTS");
    require(clock.submit(1152, resumed, true), "backward jitter");
    require(clock.corrections() == 1, "backward PTS must not rewind");
    g = clock.take(1);
    require(g.pts == ((resumed + 5 * 2160ULL) & Mp3PcmTimeline::kMask), "monotonic output");
    Mp3PcmTimeline partial;
    require(partial.submit(1024, 0, false), "untimed partial PCM");
    require(partial.submit(4096, 90000, true), "first timed PCM within frame");
    g = partial.take(4);
    require(!g.valid && g.count == 1, "do not retag old untimed PCM");
    g = partial.take(3);
    require(g.valid && g.count == 3 && g.pts == 90240, "partial PCM boundary");
    std::cout << "MP3 PCM timeline: OK\n";
}
