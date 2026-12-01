#include "media/ObserverClockRecovery.h"
#include <cstdlib>
#include <iostream>
using dvbstreamer5::media::mpegts::ObserverClockRecovery;
using namespace std::chrono;
static void check(bool ok) { if (!ok) std::abort(); }
int main() {
    for (auto rate : {4500000ULL, 6500000ULL}) {
        ObserverClockRecovery c;
        const auto period = nanoseconds(1316ULL * 8ULL * 1000000000ULL / rate);
        check(c.correction(period) == nanoseconds(0));
        for (int i = 0; i < 36; ++i) {
            c.reanchor(milliseconds(120));
            nanoseconds total{}, elapsed{};
            while (total < milliseconds(120)) {
                auto step = c.correction(period);
                check(step > nanoseconds(0) && step <= period / 51);
                total += step;
                elapsed += period - step;
                check(elapsed < seconds(7));
            }
            check(total == milliseconds(120));
            check(c.pendingUs() == 0);
            check(c.correction(period) == nanoseconds(0));
        }
        check(c.recoveredUs() == 4320000);
        check(c.abandonedUs() == 0);
        c.reanchor(milliseconds(300));
        c.reanchor(milliseconds(300));
        check(c.pendingUs() == 500000 && c.abandonedUs() == 100000);
        c.reanchor(seconds(20));
        check(c.pendingUs() == 0 && c.abandonedUs() == 20600000);
        c.reanchor(milliseconds(120));
        c.reset();
        check(c.pendingUs() == 0 && c.abandonedUs() == 20720000);
    }
    std::cout << "Observer recovery: OK\n";
}
