#include "media/ObserverDtsReserveWindow.h"
#include "media/ObserverPcrReserve.h"
#include <cstdlib>
#include <iostream>
using namespace dvbstreamer5::media::mpegts;
static void require(bool ok, const char* why) {
    if (!ok) { std::cerr << why << '\n'; std::exit(1); }
}
int main() {
    using W = ObserverDtsReserveWindow;
    W::Recent r;
    const auto t = W::kHz;
    require(!r.safe(t,100000), "unknown sample");
    r.record(98776,t);
    require(!r.safe(t,100000), "low sample blocks");
    r.record(185000,t+27000);
    require(r.safe(t+54000,100000), "recovery after historical low");
    require(!r.safe(t+W::kHz,100000), "stale sample blocks");
    require(!r.safe(t,100000), "backward clock blocks");
    r.record(185000,W::kWrap-27000);
    require(r.safe(27000,100000), "wrap freshness");
    r = {};
    require(!r.safe(27000,100000), "reset invalidates");
    require(W::fits(t,t+W::kHz/5,100,4000000), "queued PES fits");
    require(!W::fits(t,t+W::kHz/20,100,4000000), "queued PES too near");
    require(!W::fits(t,t-1,1,4000000), "past DTS");
    require(!W::fits(t,t+W::kHz/5,0,4000000), "unknown size");
    ObserverPcrReserve reserve;
    using B=ObserverPcrReserve::Block;
    require(reserve.block(4100000,4000000,1000)==B::Rate,"rate");
    require(reserve.block(3990000,4000000,2097152)==B::Queue,"queue");
    for (int i=0;i<16;++i) reserve.borrow();
    require(reserve.block(3990000,4000000,1000)==B::Credit,"credit");
    reserve.repay(true);
    require(reserve.block(3990000,4000000,1000)==B::None,"credit recovers");
    std::cout << "V660 recent DTS reserve: OK\n";
}
