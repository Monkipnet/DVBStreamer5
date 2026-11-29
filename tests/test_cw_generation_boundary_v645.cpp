#include "ca/backends/newcamd/CwGenerationBoundary.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace dvbstreamer5::ca::newcamd;
static void check(bool value) { if (!value) std::abort(); }
struct Slot {
    bool pendingValid = false;
    uint8_t pendingEcmMode = 0;
    std::array<uint8_t,8> pendingCw{};
    unsigned active = 1, activeMode = 1;
};
static void stage(Slot& s, uint8_t generation, uint8_t mode) {
    s.pendingValid=true; s.pendingEcmMode=mode; s.pendingCw.fill(generation);
}
static void testBoundary(bool odd, std::size_t lanes) {
    Slot even, oddSlot;
    auto& s=odd?oddSlot:even;
    auto& peer=odd?even:oddSlot;
    std::vector<unsigned> decoded;
    std::size_t queued=lanes, peerQueued=3;
    stage(s,2,7);
    stage(peer,3,8);
    unsigned installs=0, drains=0;
    auto drain=[&] {
        ++drains;
        check(s.active==1 && s.activeMode==1);
        for (std::size_t i=0;i<queued;++i) decoded.push_back(s.active);
        queued=0;
    };
    auto install=[&](uint8_t mode,const uint8_t* key) {
        check(queued==0);
        ++installs; s.active=key[0]; s.activeMode=mode;
    };
    check(activatePendingCw(s,queued,drain,install));
    check(s.active==2 && s.activeMode==7 && installs==1);
    check(drains==(lanes?1U:0U));
    check(decoded.size()==lanes);
    for(auto gen:decoded) check(gen==1);
    check(!s.pendingValid && s.pendingEcmMode==0 && s.pendingCw[0]==0);
    check(peer.active==1 && peer.pendingValid && peerQueued==3);
    check(!activatePendingCw(s,queued,drain,install) && installs==1);
}
int main() {
    for(bool odd:{false,true})
        for(std::size_t lanes:{0U,1U,7U,77U,127U}) testBoundary(odd,lanes);
    Slot s;
    stage(s,2,7);
    std::size_t queued=1;
    unsigned installs=0;
    auto install=[&](uint8_t mode,const uint8_t* key) {
        ++installs; s.active=key[0]; s.activeMode=mode;
    };
    check(!activatePendingCw(s,queued,[]{},install));
    check(s.pendingValid && s.active==1 && installs==0);
    queued=0;
    const std::array<uint8_t,8> newer{{4,4,4,4,4,4,4,4}};
    installSupersedingCw(s,9,newer.data(),install);
    check(s.active==4 && s.activeMode==9 && installs==1 && !s.pendingValid);
    check(!activatePendingCw(s,queued,[]{},install) && s.active==4);
    for(unsigned n:{1U,5U,20U,60U}) {
        std::vector<Slot> services(n);
        for(auto& x:services) stage(x,5,3);
        std::size_t q=1;
        auto& first=services[0];
        check(activatePendingCw(first,q,[&]{q=0;},
            [&](uint8_t mode,const uint8_t* key){first.active=key[0];first.activeMode=mode;}));
        check(first.active==5);
        for(unsigned i=1;i<n;++i) check(services[i].active==1 && services[i].pendingValid);
    }
    std::cout<<"V645 synthetic CW generation boundary tests passed\n";
}
