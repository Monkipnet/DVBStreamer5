#include "media/ObserverPcrReserve.h"
#include <cstdlib>
#include <iostream>
using dvbstreamer5::media::mpegts::ObserverPcrReserve;
static void require(bool ok, const char* why) {
    if (!ok) { std::cerr << why << '\n'; std::exit(1); }
}
int main() {
    ObserverPcrReserve r;
    auto ok = [&] { return r.eligible(3990000,4000000,1100000,true,true,true); };
    require(ok(), "near full rate");
    require(r.eligible(4050000,4000000,1100000,true,true,true), "transient rate estimate");
    require(!r.eligible(4075201,4000000,1100000,true,true,true), "rate ceiling");
    require(!r.eligible(0,4000000,1100000,true,true,true), "unknown rate");
    require(!r.eligible(3990000,4000000,ObserverPcrReserve::kQueueLimit,true,true,true), "queue ceiling");
    require(!r.eligible(3990000,4000000,0,true,true,true), "empty queue");
    require(!r.eligible(3990000,4000000,1100000,false,true,true), "missing bracket");
    require(!r.eligible(3990000,4000000,1100000,true,false,true), "audio deadline");
    require(!r.eligible(3990000,4000000,1100000,true,true,false), "video deadline");
    for (unsigned i=0; i<16; ++i) { require(ok(), "bounded credit"); r.borrow(); }
    require(!ok() && r.debt()==16 && r.borrowed()==16, "credit exhausted");
    r.repay(false);
    require(!ok(), "outage does not repay");
    r.repay(true);
    require(ok() && r.debt()==15, "actual null repays one");
    r.borrow();
    require(!ok() && r.borrowed()==17, "reused slot");
    std::cout << "V659 observer PCR reserve: OK\n";
}
