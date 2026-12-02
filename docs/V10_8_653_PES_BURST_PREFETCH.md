# V10.8.653 — bounded burst lookahead and PES deadline diagnostics

V652 field test: SD guard tripped at 323.144 ms absolute PCR phase error
after 25 insertions; HD at 258.360 ms after 3887 insertions. The sign was
not logged, so the measurements alone do not prove a large-PES cause.
HD's internal nominal slot gap while active was 20.147 ms, not a
receiver arrival-time measurement. Both returned to V651 PCR behavior.

V653 keeps the 250-ms phase guard, 20-ms insertion policy, 8-MiB queue,
physical CBR and V651 MP3 fix. The existing opt-in selector
DVBSTREAMER5_OBSERVER_PCR_SMOOTH_STREAM_IDS enables the experiment.
Default, WISI/direct UDP, fixed-PCR and non-transcoded paths remain as
before. Remove the selector and restart to disable the experiment.

The V651 interpolation schedules each packet using adjacent source PCRs.
It cannot anticipate a future PES whose TS packet count exceeds the
capacity of its PCR interval. The native mux's video PCR is DTS minus
500 ms. V653 considers future reference PCR anchors (at most 64 and
one second ahead), reserves enough FIFO slots to reach their deadlines,
including conservative periodic PCR overhead, and uses otherwise idle
slots up to 200 ms earlier than nominal. It does not reorder/drop packets
or alter PTS/DTS. Does not prefetch across known PCR discontinuity.
The first source anchor and fixed transport clock remain unchanged.
If the guard trips, prefetch and smoothing both stop until restart.

This is a bounded lookahead correction, not a complete T-STD/VBV
scheduler. A physically infeasible burst, inconsistent timestamps,
source starvation or actual network stall can still defeat it. Sending
earlier can increase receiver buffer occupancy, so real decoder checks
are required. Do not raise the phase guard.

PCR SMOOTH telemetry now includes prefetched_packets, signed
last_phase_us (output minus source PCR; freezes at guard), video/audio
PES counts, late counts, max TS bytes per completed PES and minimum
first/last payload lead to DTS (PTS if DTS absent). Zero PES count
means no completed measured PES. Negative lead means the final payload
slot is later than its decode timestamp, not a measured viewer A/V offset.
Stats are nominal slot-clock diagnostics for native SPTS while the output
clock is active; they do not measure network arrival or decoder occupancy.
Open PES are discarded at clock reset/guard. An unbounded video PES is
finalized at the next PUSI on its PID using the saved last payload time.

Standalone regression reproduces 304.776-ms maximum lateness at 4 Mbit/s
with a 900-TS-packet burst every second and obtains 104.744 ms with
prefetch; early advance remains bounded by 200 ms. It models periodic
PCR overhead and wrap. The same test checks per-track PES lead, late PES,
wrap and clock reset. Existing V652 integration fixtures remain in CI.
Full compilation and real HD/SD receiver validation are separate.
