# V10.8.652 — bounded periodic PCR experiment

V651 retained the adaptive source-PCR bracket scheduler and the MP3 PCM
clock fix. Early source measurements show 25 PCR/s but physical arrival
gaps up to 645.6 ms on HD and 355.3 ms on SD. Low average drift does not
establish good PCR cadence. Large access units and limited physical TS
capacity can delay PCR carried at the next PES boundary.

V652 adds a **disabled-by-default, selected-stream-only** SPTS observer
clock. It is restricted to transcoded standalone observed CBR using
the adaptive timeline; VBR, fixed-PCR, shared direct UDP/WISI CBR and
nonselected streams keep the previous code path. Configure:
```
DVBSTREAMER5_OBSERVER_PCR_SMOOTH_STREAM_IDS=stream-1794467262105,stream-1795372716115
```
Set the environment before service start. Remove it and restart to return
to V651 PCR behavior without changing the version.

After the first emitted reference PCR in adaptive mode, derive one
nominal transport-slot STC from that source PCR. Re-stamp existing PCR
on the reference PID onto that same clock; merely adding PCR while
preserving conflicting original values could cause backward jumps.
At 20 ms without PCR, inject adaptation-only PCR with the most recent
payload CC. Prefer a NULL slot; displace a useful slot only with at
least 75.2 kbit/s estimated headroom and less than 7 MiB queued.
Original payload, PES timestamps, PID, ordering and physical CBR
remain intact. No new startup buffer. Other PCR PIDs are untouched.

Guard: require next original reference PCR lookahead; do not insert
over a known discontinuity, in starvation, or more than 250 ms ahead
of the next original PCR. A phase deviation over 250 ms at an original
PCR latches smoothing off until restart and signals the discontinuity
on that packet. This is a provisional protection, not proof of T-STD
decoder buffer compliance or a guarantee of A/V sync. An explicit input
PCR discontinuity reanchors; it does not clear a latched guard. Real
scheduler stalls or insufficient headroom can still exceed 40 ms.

Producer emits one NATIVE OBSERVED CBR PCR SMOOTH summary every 30 s
(and at guard transition): active, guard, inserted, restamped,
max_phase_us, max_gap_slots_us (nominal slot gap, not network arrival),
deferred_slots, queued_bytes. No extra logging on the deadline worker.

Tests cover the clock policy and simulated 600-ms PCR spacing at
4/5.3 Mbit/s, preserving payload/CC and targeting <=21 ms nominal PCR
gaps; a compressed AU case must trigger the guard. Not a substitute
for actual TS capture, PTS/DTS, audio/video decode, buffer and receiver
validation. Do not interrupt the running V651 baseline test.
