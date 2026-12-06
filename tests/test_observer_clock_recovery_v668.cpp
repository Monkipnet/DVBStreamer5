#include "media/ObserverClockRecovery.h"
#include <cstdlib>
#include <iostream>
using dvbstreamer5::media::mpegts::ObserverClockRecovery;
using namespace std::chrono;
static void check(bool ok){if(!ok)std::abort();}
int main(){
    for(auto rate:{4500000ULL,6500000ULL}){
        ObserverClockRecovery c;c.enableAdaptive();
        const auto period=nanoseconds(10528ULL*1000000000ULL/rate);
        auto now=ObserverClockRecovery::Clock::time_point(seconds(1));
        // More than V667's cap in a cluster of short stalls.
        for(int i=0;i<12;++i)c.reanchor(milliseconds(90));
        check(c.pendingUs()==1080000&&c.abandonedUs()==0);
        check(c.adaptiveCorrection(period,now,false,false,600)==nanoseconds(0));
        check(c.adaptiveCorrection(period,now,true,false,149)==nanoseconds(0));
        check(c.pendingUs()==1080000&&c.pausedUs()>0);
        auto step=c.adaptiveCorrection(period,now,true,false,200);
        check(step>nanoseconds(0)&&step<=period/101);
        while(c.pending()){
            step=c.adaptiveCorrection(period,now,true,false,450);
            check(step>nanoseconds(0)&&step<=period/51);
            now+=period-step;
        }
        check(c.recoveredUs()==1080000&&c.abandonedUs()==0);
        c.reanchor(milliseconds(1200));c.reanchor(milliseconds(1000));
        check(c.pendingUs()==2000000&&c.abandonedUs()==200000);
        check(c.adaptiveCorrection(period,now,false,true,0)==nanoseconds(0));
        check(c.pendingUs()==0&&c.abandonedUs()==2200000&&c.outageResets()==1);
        c.reanchor(milliseconds(500));
        c.adaptiveCorrection(period,now,false,false,0);
        c.adaptiveCorrection(period,now+seconds(181),false,false,0);
        check(c.pendingUs()==0&&c.timeoutResets()==1&&c.abandonedUs()==2700000);
        c.reanchor(seconds(20));
        check(c.pendingUs()==0&&c.abandonedUs()==22700000);
    }
    std::cout<<"V668 bounded adaptive recovery: PASS\n";
}
