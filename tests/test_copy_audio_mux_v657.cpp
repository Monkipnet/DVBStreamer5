#include "media/CopyAudioMuxPolicy.h"
#include <cstdlib>
#include <iostream>
using namespace dvbstreamer5::media::transcode;
using namespace std::chrono;
static void require(bool ok, const char* why) {
    if (!ok) { std::cerr << why << '\n'; std::exit(1); }
}
int main() {
    require(copyAudioMuxSelected("sd", "copy", "mp3", "sd"), "SD selected");
    require(!copyAudioMuxSelected("sd", "copy", "mp3", nullptr), "default off");
    require(!copyAudioMuxSelected("hd", "h264", "aac", "hd"), "HD unchanged");
    require(!copyAudioMuxSelected("sd", "copy", "copy", "sd"), "pure copy unchanged");
    require(!copyAudioMuxSelected("other", "copy", "mp3", "sd"), "exact selector");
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
    std::cout << "V657 copy/audio mux policy: OK\n";
}
