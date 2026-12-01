#include "media/AsyncHlsInput.h"
#include <chrono>
#include <cstdlib>
#include <future>
#include <vector>
using dvbstreamer5::media::hls::AsyncHlsInput;
using namespace std::chrono;
static void check(bool v) { if (!v) std::abort(); }
int main() {
    AsyncHlsInput q(8);
    std::promise<void> entered, release;
    auto enteredFuture = entered.get_future();
    auto releaseFuture = release.get_future();
    std::vector<int> seen;
    bool finished = false;
    q.start([&](const AsyncHlsInput::Data& d) {
        seen.push_back(d.front());
        if (d.front() == 1) { entered.set_value(); releaseFuture.wait(); }
        return true;
    }, [&]{ seen.push_back(99); return true; }, [&]{ finished = true; });
    std::uint8_t a[4]{1}, b[4]{2}, c[4]{3};
    check(q.submit(a,4));
    check(enteredFuture.wait_for(seconds(2)) == std::future_status::ready);
    // Submit and overflow must complete even while writer cannot progress.
    auto submit = std::async(std::launch::async, [&] {
        return q.submit(b,4) && !q.submit(c,4) && !q.accepting();
    });
    check(submit.wait_for(seconds(2)) == std::future_status::ready);
    check(submit.get());
    check(!q.error().empty());
    release.set_value();
    q.stop();
    check(finished && seen == std::vector<int>({1,2}));
    // Restart, ordered control barrier, drain, no stale chunks.
    seen.clear(); finished = false;
    q.start([&](const AsyncHlsInput::Data& d){seen.push_back(d.front());return true;},
        [&]{seen.push_back(99);return true;},[&]{finished=true;});
    check(q.submit(a,4));
    check(q.sourceSwitched());
    check(q.submit(c,4));
    q.stop();
    check(finished && seen == std::vector<int>({1,99,3}));
    check(q.error().empty());
    // Failed disk operation closes only this queue.
    q.start([](const AsyncHlsInput::Data&){return false;},
        []{return true;},[]{});
    check(q.submit(a,4));
    q.stop();
    check(!q.error().empty());
}
