#include "media/ObserverPcrClock.h"
#include <cstdlib>
#include <iostream>
using dvbstreamer5::media::mpegts::ObserverPcrClock;
static void require(bool ok, const char* message) {
    if (!ok) { std::cerr << message << '\n'; std::exit(1); }
}
int main() {
    constexpr auto rate = 4000000ULL;
    constexpr auto hz = ObserverPcrClock::kHz;
    constexpr auto wrap = ObserverPcrClock::kWrap;
    ObserverPcrClock c;
    require(!c.active(), "unanchored clock");
    require(!c.canInsert(0, rate, 0, false), "no PCR before first anchor");
    const auto base = wrap - hz / 10;
    require(c.observe(base, 0, rate, false).ticks == base, "initial phase");
    const auto slot = 1600ULL;
    const auto expected = (base + slot * 1504ULL * hz / rate) % wrap;
    require(c.predict(slot, rate) == expected, "physical clock across wrap");
    require(c.canInsert(slot, rate, expected, false), "normal insertion");
    require(!c.canInsert(slot, rate, expected, true), "known discontinuity");
    auto r = c.observe((expected + hz / 10) % wrap, slot, rate, false);
    require(!r.guard && r.ticks == expected && c.restamped() == 1, "bounded correction");
    require(c.maxPhaseTicks() == hz / 10, "phase telemetry");
    r = c.observe(42, slot + 1, rate, true);
    require(r.ticks == 42 && c.active(), "explicit reset reanchors");
    const auto later = slot + 1 + 1600;
    require(!c.canInsert(later, rate, 42 + hz / 25, false), "compressed large AU cannot advance PCR unchecked");
    r = c.observe(42 + hz / 25, later, rate, false);
    require(r.guard && r.ticks == 42 + hz / 25 && !c.active(), "unsafe phase falls back");
    r = c.observe(123, later + 1, rate, true);
    require(!r.guard && r.ticks == 123 && !c.active(), "fallback latches until restart");
    // V655: a positive phase over 250 ms may continue only when the
    // native DTS transport-budget proof is present and source advances.
    ObserverPcrClock native;
    native.observe(100*hz,0,rate,false);
    const auto pos=1600ULL;
    const auto src=100*hz+hz/4;
    r=native.observe(src,pos,rate,false,true);
    require(!r.guard && native.acceptedNativePhases()==1 && native.active(),"V655 verified native phase");
    r=native.observe(src+hz/25,pos+100,rate,false,true,true);
    require(r.guard && !native.active(),"V655 actual deadline violation overrides proof");
    ObserverPcrClock negative;
    negative.observe(100*hz,0,rate,false);
    r=negative.observe(101*hz,100,rate,false,true);
    require(r.guard,"V655 negative phase still guarded");
    ObserverPcrClock backwards;
    backwards.observe(100*hz,0,rate,false);
    r=backwards.observe(99*hz,100,rate,false,true);
    require(r.guard,"V655 backward source still guarded");
    require(ObserverPcrClock::selected("sd", "hd,sd"), "exact selector");
    require(!ObserverPcrClock::selected("s", "hd,sd"), "no partial selector");
    require(!ObserverPcrClock::selected("sd", nullptr), "default disabled");
    std::cout << "V652 observer PCR clock: OK\n";
}
