#include "media/SteadyWarningGate.h"
#include <cstdlib>
#include <chrono>
using dvbstreamer5::media::SteadyWarningGate;
using namespace std::chrono;
static void check(bool ok) { if (!ok) std::abort(); }
int main() {
    SteadyWarningGate a, b;
    const auto t = SteadyWarningGate::Clock::time_point{};
    check(a.allow(t));
    for (int i = 0; i < 5000; ++i) check(!a.allow(t + milliseconds(i)));
    check(b.allow(t + seconds(1)));
    check(a.allow(t + seconds(5)));
    check(!a.allow(t + seconds(5)));
    check(a.allow(t + seconds(10)));
    check(b.allow(t + seconds(10)));
}
