# V10.8.655 — native DTS guard experiment

V654 live report: HD/SD both latched guard, phase +384.790/+294.632 ms.
Before guard, zero late PES (HD 3837 audio, 2046 video; SD 4218 audio,
2549 video), minimum audio lead 99.162/98.528 ms. Those counters stop
when smoothing stops and do not prove whole-test success.

The native mux writes PCR at the first video PES packet as DTS minus
500 ms. Thus a positive phase excursion can describe placement of the
original PCR-bearing packet, not necessarily an expired decode deadline.
V655 does not simply raise the fixed 250-ms threshold. It adds a second
explicit opt-in on top of V654 selected smoothing:
```
DVBSTREAMER5_OBSERVER_NATIVE_DTS_GUARD_STREAM_IDS=stream-1794467262105,stream-1795372716115
```
The existing DVBSTREAMER5_OBSERVER_PCR_SMOOTH_STREAM_IDS must also select
these streams. Without the new selector V654 behavior is preserved.
Nonselected, direct UDP/WISI and distribution paths remain unchanged.

Positive phase beyond 250 ms can continue ONLY with native video PES
headers confirming DTS-PCR=500 ms, valid consecutive queued reference
boundaries, monotonic source step, and a projected physical transmission
budget leaving 50 ms before DTS. Count all original intervening TS
positions, including other PIDs and audio placeholders, plus periodic PCR
overhead. This is a capacity estimate, NOT a guarantee of actual scheduling
or decoder-buffer compliance. Negative excursions retain 250-ms guard.
Missing lookahead, invalid headers, reset, or insufficient budget cannot
authorize the exception. The independent nominal output STC is unchanged;
no source PTS/DTS rewriting.

While active, measure every recognized video/audio payload packet's
lead against output STC; a negative lead or lead over one second blocks
synthetic PCR and triggers guarded fallback on the next original PCR.
Explicit source discontinuity reanchors and discards open PES state.
Do not hide source clock jumps or keep an unbounded phase exception.

V654 urgent audio can continue after a latched PCR guard only when a
separate fallback interpolation is credible: latest original PCR age <=100
ms, forward next PCR interval <=100 ms, predicted clock no more than 20
ms ahead of next anchor, and no discontinuity. Otherwise no fallback
priority. Count fallback moves separately; frozen active PES stats are
not extended with uncertain clocks. No PCR-only packets after guard.
Original FIFO positions and payload/CC are preserved.

New diagnostics: native_dts_guard, dts_accepted_phases, dts_rejected_phases,
fallback_audio_packets, guard_head_ts_bytes, deadline_violations.
The original phase maximum remains visible even when an exception
is accepted. guard_head_ts_bytes includes all TS positions until the
next reference, not elementary frame size.

Unit test covers native DTS parsing across wrap, sufficient/insufficient
capacity, expired/unknown deadline, and fallback clock validation.
Clock tests cover positive proof exception, negative/backward rejection,
and actual deadline violation. Full pacer regression and build in CI.
No T-STD/VBV model yet; receiver decode and buffer verification required.
