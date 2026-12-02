#include "media/CbrTsPacer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <limits>

using namespace dvbstreamer5::media::mpegts;
using Clock = std::chrono::steady_clock;
static constexpr std::uint64_t kHz = 27000000ULL;
static constexpr std::uint64_t kWrap = (1ULL << 33U) * 300ULL;
static constexpr std::uint64_t kBitrate = 3000000ULL;

static void require(bool ok, const char* message) {
    if (!ok) { std::cerr << message << '\n'; std::exit(1); }
}

static Packet packet(std::uint64_t index, std::uint64_t pcr,
                     bool withPcr = true, bool discontinuity = false) {
    Packet p;
    p.fill(0xff);
    p[0] = 0x47; p[1] = 0x41; p[2] = 0; // PID 256, PES start
    p[3] = static_cast<std::uint8_t>((withPcr ? 0x30 : 0x10) | (index & 15U));
    if (withPcr) {
        p[4] = 7; p[5] = discontinuity ? 0x90 : 0x10;
        const auto base = (pcr % kWrap) / 300ULL, ext = pcr % 300ULL;
        p[6] = base >> 25U; p[7] = base >> 17U; p[8] = base >> 9U;
        p[9] = base >> 1U; p[10] = ((base & 1U) << 7U) | 0x7eU | (ext >> 8U);
        p[11] = ext;
    }
    const unsigned start = withPcr ? 12 : 4;
    p[start] = 0; p[start+1] = 0; p[start+2] = 1; p[start+3] = 0xe0;
    p[start+4] = 0; p[start+5] = 0; p[start+6] = 0x80;
    p[start+7] = 0xc0; p[start+8] = 10; // both PTS and DTS
    const auto timestamp = [&](unsigned at, std::uint64_t value, unsigned prefix) {
        p[at] = prefix | ((value >> 29U) & 14U) | 1U;
        p[at+1] = value >> 22U; p[at+2] = ((value >> 14U) & 0xfeU) | 1U;
        p[at+3] = value >> 7U; p[at+4] = ((value << 1U) & 0xfeU) | 1U;
    };
    timestamp(start+9, pcr/300ULL + 45000ULL, 0x30);
    timestamp(start+14, pcr/300ULL + 40000ULL, 0x10);
    return p;
}

static std::uint64_t readPcr(const Packet& p) {
    const auto base = (std::uint64_t(p[6]) << 25U) | (std::uint64_t(p[7]) << 17U) |
        (std::uint64_t(p[8]) << 9U) | (std::uint64_t(p[9]) << 1U) | (p[10] >> 7U);
    return base * 300ULL + ((p[10] & 1U) << 8U) + p[11];
}

// Ten virtual minutes: no sleeping and no hardware. Queue the actual packet
// bytes so any reordering, loss, PCR/PTS/DTS/CC modification fails the test.
static long double simulate(bool precise, bool resetClock) {
    CbrTsPacer pacer(3000808ULL, precise); // user's exact 4500-ms source profile
    std::deque<Packet> expected;
    const auto epoch = Clock::time_point(std::chrono::seconds(1));
    std::uint64_t nextInput = 0, nextPcr = 0, index = 0, sent = 0;
    std::uint64_t outputSlots = 0, firstPcr = 0, previousPcr = 0;
    long double firstOutput = 0, elapsedSource = 0;
    long double minimum = std::numeric_limits<long double>::max();
    long double maximum = -minimum;
    bool havePcr = false, resetDone = false;
    std::uint64_t resetOffset = 0;
    std::uint64_t pcrSamples = 0;
    unsigned nullCc = 0;
    for (std::uint64_t datagramIndex = 0;; ++datagramIndex) {
        const auto wall = datagramIndex * 1316ULL * 8ULL * 1000000000ULL / kBitrate;
        if (wall > 600000000000ULL) break;
        while (nextInput <= wall) {
            const auto rate = resetClock ? 2500000ULL :
                ((nextInput / 15000000000ULL) & 1U ? 2800000ULL : 2000000ULL);
            const bool withPcr = nextInput >= nextPcr;
            const bool reset = resetClock && withPcr && !resetDone && nextInput > 7000000000ULL;
            if (reset) { resetDone = true; resetOffset = 5ULL * kHz; }
            const auto ticks = (kWrap - kHz + nextInput * kHz / 1000000000ULL - resetOffset) % kWrap;
            auto p = packet(index++, ticks, withPcr, reset);
            require(pacer.enqueueAt(p, epoch + std::chrono::nanoseconds(nextInput)), "queue overflow below target");
            expected.push_back(p);
            if (withPcr) nextPcr = nextInput + 20000000ULL;
            nextInput += 188ULL * 8ULL * 1000000000ULL / rate;
        }
        if (wall < 4500000000ULL) continue;
        CbrDatagram datagram;
        require(pacer.emitDatagram(epoch + std::chrono::nanoseconds(wall), datagram), "missing CBR datagram");
        static_assert(sizeof(datagram) == 1316, "WISI datagram format");
        for (const auto& p : datagram) {
            const auto slot = outputSlots++;
            const auto pid = ((p[1] & 31U) << 8U) | p[2];
            if (pid == 0x1fffU) {
                require((p[3] & 15U) == (nullCc++ & 15U), "NULL continuity changed");
                continue;
            }
            require(!expected.empty() && p == expected.front(), "media bytes/order/CC/PCR/PTS/DTS changed");
            expected.pop_front(); ++sent;
            if ((p[3] & 0x20U) == 0) continue;
            const auto ticks = readPcr(p);
            const auto outputTime = static_cast<long double>(slot) * 188ULL * 8ULL * kHz / kBitrate;
            if (!havePcr) {
                havePcr = true; firstPcr = previousPcr = ticks; firstOutput = outputTime;
            } else {
                // Discontinuities are legal but must not discard queued data.
                if ((p[5] & 0x80U) == 0) elapsedSource += (ticks + kWrap - previousPcr) % kWrap;
                else elapsedSource += 20000000.0L * kHz / 1000000000.0L;
                previousPcr = ticks;
            }
            (void)firstPcr;
            const auto phase = (outputTime - firstOutput - elapsedSource) * 1000.0L / kHz;
            minimum = std::min(minimum, phase); maximum = std::max(maximum, phase);
            ++pcrSamples;
        }
    }
    require(pcrSamples > 29000 && sent > 800000, "long-duration test did not exercise media");
    require(pacer.sourceOverTargetWindows() == 0, "fixture exceeds configured target");
    std::cout << (precise ? "PCR intervals" : "legacy average")
              << (resetClock ? " wrap/reset" : " VBR") << ": phase range "
              << static_cast<double>(minimum) << ".." << static_cast<double>(maximum) << " ms\n";
    return maximum - minimum;
}

static void legacyAndFallback() {
    for (const auto target : {3000000ULL, 3000699ULL, 3000799ULL, 3000808ULL}) {
        CbrTsPacer original(target), disabled(target, false), enabled(target, true);
        const auto time = Clock::time_point(std::chrono::seconds(1));
        // With no PCR both paths must use the original rate fallback.
        for (unsigned i = 0; i < 400; ++i) {
            const auto p = packet(i, 0, false);
            require(original.enqueueAt(p,time) && disabled.enqueueAt(p,time) && enabled.enqueueAt(p,time), "fallback enqueue");
        }
        for (unsigned i = 0; i < 150; ++i) {
            CbrDatagram a,b,c;
            const auto now = time + std::chrono::milliseconds(i * 4);
            require(original.emitDatagram(now,a) && disabled.emitDatagram(now,b) && enabled.emitDatagram(now,c), "fallback emit");
            require(a == b && a == c, "legacy/no-PCR fallback changed");
        }
        if (target != 3000808ULL) require(!enabled.sourceTimelinePacing(), "fixed/zero-buffer mode changed");
    }
    // Even with real PCRs, the opt-in must never change Fixed PCR behavior.
    CbrTsPacer oldFixed(3000000), optInFixed(3000000,true);
    for (unsigned i = 0; i < 400; ++i) {
        auto p = packet(i, kHz + i * 27000ULL);
        require(oldFixed.enqueue(p) && optInFixed.enqueue(p), "fixed enqueue");
    }
    for (unsigned i = 0; i < 150; ++i) {
        CbrDatagram a,b;
        const auto now = Clock::time_point(std::chrono::seconds(20));
        require(oldFixed.emitDatagram(now,a) && optInFixed.emitDatagram(now,b), "fixed emit");
        require(a == b, "Fixed PCR packet changes");
    }
}

static void observerLateWakeups() {
    CbrTsPacer pacer(3000799ULL);
    const auto epoch = Clock::time_point(std::chrono::seconds(1));
    require(pacer.enqueueAt(packet(0, 0, false), epoch), "observer fixture enqueue");
    constexpr std::uint64_t periodNs = 1316ULL * 8ULL * 1000000000ULL / 3000000ULL;
    std::uint64_t datagrams = 0;
    for (std::uint64_t i = 0; i < 1200; ++i) {
        const auto now = epoch + std::chrono::nanoseconds(i * periodNs * 4ULL / 3ULL);
        CbrDatagram output;
        while (pacer.nextDatagram(now, output)) {
            ++datagrams;
            require(datagrams < 1700, "observer catch-up unbounded");
        }
    }
    require(datagrams >= 1590 && datagrams <= 1601,
            "observer long-term CBR fell behind scheduler wakeups");
    CbrDatagram output;
    const auto afterStall = epoch + std::chrono::seconds(20);
    require(pacer.nextDatagram(afterStall, output), "observer stall reanchor");
    require(!pacer.nextDatagram(afterStall, output),
            "observer stall caused an unbounded catch-up burst");
}

static void observerBoundedRecovery() {
    for (const auto rate : {4500799ULL, 6500799ULL}) {
        CbrTsPacer pacer(rate);
        const auto epoch = Clock::time_point(std::chrono::seconds(1));
        require(pacer.enqueueAt(packet(0, 0, false), epoch), "recovery fixture");
        CbrDatagram output;
        require(pacer.nextDatagram(epoch, output), "initial output");
        const auto stall = pacer.nextDeadline() + std::chrono::milliseconds(120);
        require(pacer.nextDatagram(stall, output), "stall output");
        require(!pacer.nextDatagram(stall, output), "stall burst");
        require(pacer.observerLateReanchors() == 1, "stall count");
        require(pacer.observerRecoveryPendingUs() > 119000, "missing recovery debt");
        for (unsigned i = 0; i < 10000 && pacer.observerRecoveryPendingUs(); ++i) {
            const auto next = pacer.nextDeadline();
            require(pacer.nextDatagram(next, output), "recovery datagram");
            require(!pacer.nextDatagram(next, output), "recovery burst");
        }
        require(pacer.observerRecoveredUs() >= 119999, "recovery incomplete");
        require(pacer.observerRecoveryPendingUs() == 0, "debt remains");
        require(pacer.nextDeadline() - stall < std::chrono::seconds(7), "recovery too slow");
    }
}


static void observerAdaptiveTimeline(std::uint64_t rate = 6500000ULL,
                                     std::uint64_t lowRate = 4200000ULL,
                                     std::uint64_t highRate = 5900000ULL,
                                     std::uint64_t startupNs = 1000000000ULL) {
    // The regular zero-buffer observer stays byte-identical with a small
    // queue. There is no startup sleep and no mandatory new reservoir.
    CbrTsPacer regular(4500799ULL), adaptive(4500799ULL, false, false, true);
    const auto epoch = Clock::time_point(std::chrono::seconds(1));
    for (unsigned i = 0; i < 160; ++i) {
        auto p = packet(i, kHz + i * 54000ULL, i % 10 == 0);
        const auto now = epoch + std::chrono::milliseconds(i * 2);
        require(regular.enqueueAt(p,now) && adaptive.enqueueAt(p,now), "low queue enqueue");
    }
    for (unsigned i = 0; i < 200; ++i) {
        CbrDatagram a,b;
        const auto now = epoch + std::chrono::milliseconds(400 + i * 3);
        require(regular.emitDatagram(now,a) && adaptive.emitDatagram(now,b), "low queue emit");
        require(a == b && !adaptive.observerTimelineActive(), "healthy SD observer changed");
    }

    // HD observer: one second of queued VBR media models accumulated debt,
    // not an extra startup buffer configured in production. Alternate rates
    // well below the physical CBR capacity. Preserve every source TS packet.
    CbrTsPacer hd(rate + 799ULL, false, false, true);
    std::deque<Packet> expected;
    std::uint64_t inputNs=0, nextPcr=0, index=0, slots=0, sent=0;
    std::uint64_t firstTicks=0, firstSlot=0, pcrCount=0;
    std::size_t maxQueue=0;
    long double minPhase=1e9L, maxPhase=-1e9L;
    for (std::uint64_t d=0;;++d) {
        const auto elapsed = d * 1316ULL * 8ULL * 1000000000ULL / rate;
        if (elapsed > 120000000000ULL) break;
        const auto wall = startupNs + elapsed;
        while (inputNs <= wall) {
            const auto usefulRate = ((inputNs / 15000000000ULL) & 1ULL)
                ? highRate : lowRate;
            const bool withPcr = inputNs >= nextPcr;
            auto p = packet(index++, (kWrap - kHz + inputNs * kHz / 1000000000ULL) % kWrap, withPcr);
            require(hd.enqueueAt(p,epoch + std::chrono::nanoseconds(inputNs)), "HD observer queue overflow");
            expected.push_back(p);
            if (withPcr) nextPcr = inputNs + 20000000ULL;
            inputNs += 188ULL * 8ULL * 1000000000ULL / usefulRate;
        }
        maxQueue = std::max(maxQueue,hd.queuedBytes());
        if (d == 0) hd.reanchorDeadline(epoch + std::chrono::nanoseconds(wall));
        CbrDatagram out;
        require(hd.nextDatagram(hd.nextDeadline(),out), "HD observer missing physical slot");
        require(hd.observerTimelineActive(), "HD observer did not activate PCR lookahead");
        for (const auto& p : out) {
            const auto slot = slots++;
            if (CbrTsPacer::sourcePacketIsNull(p)) continue;
            require(!expected.empty() && p == expected.front(), "HD source TS bytes/order changed");
            expected.pop_front(); ++sent;
            if ((p[3] & 0x20U) == 0) continue;
            const auto ticks = readPcr(p);
            if (pcrCount++ == 0) {firstTicks=ticks;firstSlot=slot;}
            const auto delta = (ticks + kWrap - firstTicks) % kWrap;
            const auto phase = (static_cast<long double>(slot-firstSlot)*188ULL*8ULL/rate -
                static_cast<long double>(delta)/kHz)*1000.0L;
            minPhase=std::min(minPhase,phase); maxPhase=std::max(maxPhase,phase);
        }
    }
    require(sent > 200000 && pcrCount > 5000, "observer fixture insufficient coverage");
    require(maxQueue < 3U*1024U*1024U, "observer reservoir grew unexpectedly");
    require(maxPhase-minPhase < 1504000.0L / rate + 0.002L, "source PCR phase exceeds one TS slot");
    require(hd.sourceOverTargetWindows()==0, "HD fixture exceeds target");
    require(hd.observerLateReanchors()==0, "HD physical schedule changed");
    std::cout << "Adaptive HD observer: queue peak " << maxQueue
              << " bytes, PCR phase span " << static_cast<double>(maxPhase-minPhase) << " ms\n";
}

// V652: 600-ms original PCR spacing with a three-second live reservoir.
// Only PCR bytes may change; the FIFO of source TS payload and CC is exact.
static void observerPeriodicPcr(std::uint64_t rate, std::uint64_t usefulRate) {
    CbrTsPacer pacer(rate + 799ULL, false, false, true, true);
    const auto epoch = Clock::time_point(std::chrono::seconds(1));
    std::deque<Packet> expected;
    std::uint64_t inputNs = 0, nextPcrNs = 0, index = 0, slots = 0;
    std::uint64_t previousPcr = 0, previousSlot = 0, pcrCount = 0, inserted = 0;
    std::uint8_t lastCc = 0;
    bool haveCc = false;
    std::size_t maxQueue = 0;
    for (std::uint64_t d = 0;; ++d) {
        const auto elapsed = d * 1316ULL * 8ULL * 1000000000ULL / rate;
        if (elapsed > 18000000000ULL) break;
        const auto wall = 3000000000ULL + elapsed;
        while (inputNs <= wall) {
            const bool withPcr = inputNs >= nextPcrNs;
            const auto ticks = (kWrap - kHz + inputNs * kHz / 1000000000ULL) % kWrap;
            auto p = packet(index++, ticks, withPcr);
            require(pacer.enqueueAt(p, epoch + std::chrono::nanoseconds(inputNs)), "V652 enqueue");
            expected.push_back(p);
            if (withPcr) nextPcrNs = inputNs + 600000000ULL;
            inputNs += 188ULL * 8ULL * 1000000000ULL / usefulRate;
        }
        maxQueue = (std::max)(maxQueue, pacer.queuedBytes());
        if (d == 0) pacer.reanchorDeadline(epoch + std::chrono::nanoseconds(wall));
        CbrDatagram out;
        require(pacer.nextDatagram(pacer.nextDeadline(), out), "V652 physical slot");
        require(pacer.observerTimelineActive(), "V652 timeline");
        for (auto p : out) {
            const auto slot = slots++;
            if (CbrTsPacer::sourcePacketIsNull(p)) continue;
            const bool hasPcr = (p[3] & 0x20U) && p[4] >= 7 && (p[5] & 0x10U);
            if (hasPcr) {
                const auto ticks = readPcr(p);
                require((p[5] & 0x80U) == 0, "unexpected PCR discontinuity");
                if (pcrCount != 0) {
                    const auto gap = (ticks + kWrap - previousPcr) % kWrap;
                    require(gap > 0 && gap <= kHz * 21ULL / 1000ULL, "V652 PCR tick gap");
                    require((slot - previousSlot) * 1504ULL * 1000ULL <= rate * 21ULL,
                        "V652 PCR slot gap");
                }
                ++pcrCount;
                previousPcr = ticks;
                previousSlot = slot;
            }
            if ((p[3] & 0x30U) == 0x20U) {
                require(haveCc && hasPcr && (p[3] & 15U) == lastCc,
                    "PCR-only continuity");
                require(p[1] == 1 && p[2] == 0 && p[4] == 183, "PCR-only PID/layout");
                ++inserted;
                continue;
            }
            require(!expected.empty(), "V652 unexpected payload");
            auto src = expected.front(); expected.pop_front();
            lastCc = p[3] & 15U; haveCc = true;
            if (hasPcr) std::copy_n(src.begin() + 6, 6, p.begin() + 6);
            require(p == src, "V652 changed payload/PTS/DTS/CC/order");
        }
    }
    require(pacer.observerPcrSmoothingActive() && !pacer.observerPcrGuardTripped(),
        "V652 guard tripped in feasible fixture");
    require(inserted > 750 && inserted == pacer.clockOnlyPcrPackets(), "V652 insufficient inserted PCR");
    require(pacer.observerPcrMaxGapUs() <= 21000ULL, "V652 max PCR gap");
    require(pacer.observerPcrMaxPhaseUs() < 1000ULL, "V652 phase");
    require(maxQueue < 3U*1024U*1024U, "V652 queue growth");
    require(pacer.sourceOverTargetWindows() == 0, "V652 over target");
    std::cout << "V652 periodic observer PCR at " << rate
              << " bps: " << inserted << " inserted, max gap "
              << pacer.observerPcrMaxGapUs() << " us\n";
}

// A physically infeasible 1600-packet AU with only 40 ms of source clock
// advancement must not silently advance the receiver clock by 600 ms.
static void observerPcrGuard() {
    CbrTsPacer pacer(4000799ULL, false, false, true, true);
    const auto epoch = Clock::time_point(std::chrono::seconds(1));
    const std::uint64_t base = kHz;
    for (std::uint64_t i = 0; i < 3000; ++i) {
        const bool has = i == 0 || (i >= 1600 && (i - 1600) % 60 == 0);
        const auto ticks = i < 1600 ? base : base + kHz / 25 +
            ((i - 1600) / 60) * (kHz / 25);
        require(pacer.enqueueAt(packet(i, ticks, has), epoch), "guard fixture enqueue");
    }
    pacer.reanchorDeadline(epoch + std::chrono::seconds(3));
    std::size_t useful = 0;
    bool discontinuity = false;
    for (unsigned d = 0; d < 700; ++d) {
        CbrDatagram out;
        require(pacer.nextDatagram(pacer.nextDeadline(), out), "guard physical slot");
        for (const auto& p : out) {
            if (CbrTsPacer::sourcePacketIsNull(p) || (p[3] & 0x30U) == 0x20U) continue;
            if ((p[3] & 0x20U) && p[4] >= 7 && (p[5] & 0x90U) == 0x90U) {
                require(useful == 1600, "guard signalled on wrong packet");
                require(readPcr(p) == base + kHz/25, "guard must preserve source PCR");
                discontinuity = true;
            }
            ++useful;
        }
        if (pacer.observerPcrGuardTripped()) break;
    }
    require(pacer.observerPcrGuardTripped() && discontinuity, "guard not activated");
    require(!pacer.observerPcrSmoothingActive(), "guard must disable clock");
}

// V654: audio packets are urgent near the end of a video PCR bracket.
 // The native queue contains multiple seconds of future packets. Check
 // the exact bytes and order independently on each elementary PID.
static void observerAudioPriorityIntegration() {
    constexpr std::uint64_t rate=4000000ULL, base=2ULL*kHz;
    CbrTsPacer pacer(rate+799ULL,false,false,true,true,true);
    const auto epoch=Clock::time_point(std::chrono::seconds(1));
    std::deque<Packet> videos,audios;
    std::uint64_t produced=0, videoIndex=0, audioIndex=0, actualVideo=0, actualAudio=0;
    for (std::uint64_t dg=0;dg<4000;++dg) {
        const auto elapsed=dg*1316ULL*8ULL*1000000000ULL/rate;
        const auto targetFrames=(3000000000ULL+elapsed)/40000000ULL+1;
        while (produced<targetFrames) {
            const auto ticks=base+produced*kHz/25ULL;
            for(unsigned j=0;j<78;++j) {
                auto p=packet(videoIndex++,ticks,j==0);
                if(j!=0) p[1]&=~0x40U;
                require(pacer.enqueueAt(p,epoch+std::chrono::milliseconds(produced*40)), "V654 video enqueue");
                videos.push_back(p);
            }
            for(unsigned j=0;j<2;++j) {
                // First PES establishes the audio PID before any priority is allowed.
                // Give that startup PES enough ordinary FIFO decode lead.
                auto p=packet(audioIndex++,ticks-40000ULL*300ULL+
                    (produced==0?kHz/20ULL:kHz/100ULL),false);
                p[2]=1; p[7]=0xc0;
                require(pacer.enqueueAt(p,epoch+std::chrono::milliseconds(produced*40)), "V654 audio enqueue");
                audios.push_back(p);
            }
            ++produced;
        }
        if(dg==0) pacer.reanchorDeadline(epoch+std::chrono::seconds(3));
        CbrDatagram out;
        require(pacer.nextDatagram(pacer.nextDeadline(),out),"V654 physical datagram");
        for(auto p:out) {
            if(CbrTsPacer::sourcePacketIsNull(p)||(p[3]&0x30U)==0x20U) continue;
            if(p[2]==1) {
                require(!audios.empty() && audios.front()==p,"V654 lost/duplicated/reordered audio");
                audios.pop_front();++actualAudio;
            } else {
                require(!videos.empty(),"V654 extra video");
                auto src=videos.front();videos.pop_front();
                if((p[3]&0x20U)&&p[4]>=7&&(p[5]&0x10U)) std::copy_n(src.begin()+6,6,p.begin()+6);
                require(p==src,"V654 changed video payload/CC/order");++actualVideo;
            }
        }
    }
    require(actualVideo>10000 && actualAudio>200,"V654 media did not flow");
    require(pacer.observerAudioPriorityPackets()>0,"V654 urgent audio was not prioritized");
    require(pacer.observerAudioDeadline().late==0,"V654 late audio in feasible fixture");
    require(pacer.observerPcrSmoothingActive() && !pacer.observerPcrGuardTripped(),"V654 guard in feasible fixture");
    require(pacer.observerPcrMaxGapUs()<=21000,"V654 PCR periodicity");
    require(pacer.queuedBytes()<3U*1024U*1024U,"V654 queue capacity");
    std::cout<<"V654 integration: priority="<<pacer.observerAudioPriorityPackets()
             <<" video="<<actualVideo<<" audio="<<actualAudio<<"\n";
}

int main() {
    observerAudioPriorityIntegration();
    observerPeriodicPcr(5300000ULL, 4400000ULL);
    observerPeriodicPcr(4000000ULL, 3300000ULL);
    observerPcrGuard();
    observerAdaptiveTimeline();
    // Three-second transcoder startup reservoir, HD and video-copy SD.
    observerAdaptiveTimeline(5300000ULL, 3800000ULL, 4950000ULL, 3000000000ULL);
    observerAdaptiveTimeline(4000000ULL, 2800000ULL, 3600000ULL, 3000000000ULL);
    observerBoundedRecovery();
    observerLateWakeups();
    legacyAndFallback();
    require(simulate(false,false) > 500.0L, "fixture no longer reproduces the legacy VBR phase error");
    // One TS slot is 0.5014 ms at 3 Mbit/s. PCRs stay on that timeline even
    // while the useful bitrate changes; UDP packet grouping remains 7x188.
    require(simulate(true,false) < 0.502L, "source PCR delivery exceeds one TS slot");
    require(simulate(true,true) < 2.0L, "wrap/discontinuity caused a timeline jump");
    std::cout << "Source PCR packet pacing: OK\n";
}
