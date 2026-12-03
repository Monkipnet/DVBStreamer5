#include "media/ObserverPcrReserve.h"
#include <cstdlib>
#include <iostream>
using dvbstreamer5::media::mpegts::ObserverPcrReserve;
static void require(bool ok, const char* why) {
    if (!ok) { std::cerr << why << '\n'; std::exit(1); }
}
int main() {
    using R=ObserverPcrReserve;
    using B=R::Block;
    constexpr std::uint64_t target=4000000, bytes=1200000;
    auto safe=[](std::uint64_t){ return true; };
    auto unsafe=[](std::uint64_t){ return false; };
    R r;
    auto p=r.plan(8000000,target,bytes,safe);
    require(p.block==B::None && p.limit==106,"rate spike not a veto; 40 ms cap");
    require(r.plan(0,target,bytes,safe).block==B::Rate,"unknown estimate");
    require(r.plan(8000000,target,R::kQueueLimit,safe).block==B::Queue,"full queue");
    require(r.plan(8000000,target,R::kQueueLimit-188,safe).block==B::Queue,"no strict headroom");
    require(r.plan(8000000,target,R::kQueueLimit-189,safe).limit==1,"one slot headroom");
    require(r.plan(8000000,target,bytes,unsafe).block==B::Deadline,"deadline fails closed");
    p=r.plan(8000000,target,bytes,[](std::uint64_t extra){return extra<=12;});
    require(p.block==B::None && p.limit==6,"shrinks projected debt to available slack");
    // 400 ms burst: PCR every 20 ms, no NULL during burst. V660 had
    // only 16 slots and would exhaust credit before this burst ends.
    for (unsigned i=0;i<20;++i) {
        p=r.plan(8000000,target,bytes+i*188,safe);
        require(p.block==B::None,"burst admission"); r.borrow(p.limit);
    }
    require(r.debt()==20 && r.peakDebt()==20,"burst exceeds old 16-slot cap");
    for (unsigned i=20;i<106;++i) {
        p=r.plan(8000000,target,bytes+i*188,safe);
        require(p.block==B::None,"bounded extended admission"); r.borrow(p.limit);
    }
    require(r.plan(8000000,target,bytes,safe).block==B::Credit,"hard credit limit");
    r.repay(false); require(r.debt()==106,"outage cannot repay");
    r.repay(true); require(r.plan(8000000,target,bytes,safe).limit==106,"one NULL restores credit");
    for (unsigned i=0;i<105;++i) r.repay(true);
    require(r.debt()==0 && r.borrowed()==106 && r.peakDebt()==106,"full repayment; diagnostics retained");
    require(r.plan(100000000,100000000,bytes,safe).limit==128,"absolute ceiling");
    std::cout << "V661 dynamic PCR reserve: OK\n";
}
