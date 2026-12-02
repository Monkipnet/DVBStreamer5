#include "media/CopyAudioMuxPolicy.h"
#include <cstdlib>
#include <iostream>
using namespace dvbstreamer5::media::transcode;
using namespace std::chrono;
static void require(bool ok, const char* why) {
    if (!ok) { std::cerr << why << '\n'; std::exit(1); }
}
int main() {
    require(copyAudioMuxEnabled("sd", "copy", "mp3", nullptr, nullptr, nullptr), "MP3 default on");
    require(copyAudioMuxEnabled("sd", "copy", "mp2", nullptr, nullptr, nullptr), "MP2 default on");
    require(copyAudioMuxEnabled("sd", "copy", "aac", nullptr, nullptr, nullptr), "AAC default on");
    require(!copyAudioMuxEnabled("hd", "h264", "aac", nullptr, nullptr, "hd"), "HD unchanged");
    require(!copyAudioMuxEnabled("sd", "copy", "copy", nullptr, nullptr, "sd"), "pure copy unchanged");
    require(copyAudioMuxEnabled("other", "copy", "mp3", nullptr, nullptr, "sd"), "legacy selector does not restrict default");
    require(!copyAudioMuxEnabled("sd", "copy", "mp3", "1", nullptr, nullptr), "global opt-out");
    require(copyAudioMuxEnabled("sd", "copy", "mp3", "1", nullptr, "sd"), "legacy opt-in");
    require(!copyAudioMuxEnabled("other", "copy", "mp3", "1", nullptr, "sd"), "exact legacy opt-in");
    require(!copyAudioMuxEnabled("sd", "copy", "mp3", nullptr, "sd", "sd"), "exclusion wins");
    require(copyAudioMuxEnabled("sd", "copy", "mp3", nullptr, "other", nullptr), "exact exclusion");
    const auto t = steady_clock::time_point(seconds(10));
    require(copyAudioMuxDecision(true,true,t,t,t).ready, "normal lead passes");
    auto d = copyAudioMuxDecision(false,true,t,t,t+milliseconds(350));
    require(!d.ready && d.timedWait && d.deadline==t+milliseconds(500), "wait for producer silence");
    d = copyAudioMuxDecision(false,true,t,t+milliseconds(400),t+milliseconds(500));
    require(!d.ready && d.timedWait && d.deadline==t+milliseconds(900), "recent audio prevents escape");
    d = copyAudioMuxDecision(false,true,t,t,t+milliseconds(500));
    require(d.ready && d.fallback && !d.timedWait, "bounded idle escape");
    d = copyAudioMuxDecision(false,true,t+milliseconds(300),t,t+milliseconds(500));
    require(!d.ready && d.deadline==t+milliseconds(650), "minimum queue age retained");
    d = copyAudioMuxDecision(false,false,t,t,t+seconds(20));
    require(!d.ready && !d.timedWait, "never exceed legacy hard lead");
    d = copyAudioMuxDecision(false,true,t,{},t+milliseconds(499));
    require(!d.ready && d.timedWait, "missing producer watermark bounded");
    std::cout << "V658 default copy/audio mux policy: OK\n";
}
