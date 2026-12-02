# V10.8.654 — urgent audio and extended burst lookahead experiment

Field V653, archive 2026-12-02: HD guard latched at 10:04:16,
last phase +306487 us, maximum video PES TS size 250040 bytes.
SD stayed active: network maximum PCR arrival gap 36.9 ms,
final PCR drift -0.770 ms over ~900 s; 6057/57399 audio PES were late
by nominal slot-clock measurement (minimum end lead -25616 us).
This does not establish receiver loss or actual lip sync.

V654 selected native transcoded standalone CBR only:
existing DVBSTREAMER5_OBSERVER_PCR_SMOOTH_STREAM_IDS enables both
periodic PCR and the deadline scheduler. No UI changes; no new global
default. V651 MP3, V650 distributor, WISI/direct UDP, nonselected
and fixed-PCR paths retain their existing behavior.

Urgent MPEG audio PID packets (PES stream ID C0..DF, valid DTS or PTS)
may move ahead of the video FIFO when their decode lead is <=100 ms
(and not more than one second overdue), within one nominal second
of packet positions. Only the oldest packet of the recognized audio
PID can move. No reference PCR packet is moved by audio priority.
Periodic PCR insertion and due original reference PCR take precedence.
No move across an observed discontinuity; no priority before the
first recognized audio PES has passed the FIFO head; malformed or
adaptation-only audio blocks overtaking, and a second audio PID
disables priority. MPEG private-stream audio is not prioritized.

Early packets are marked internally and retired at their original
FIFO index, without transmitting twice or spending another physical
slot. The original PCR bracket coordinates stay valid. The existing
8-MiB queue limit includes these internal placeholders until retired,
so memory is bounded. Useful bytes, same-PID CC/order, PTS/DTS and
physical CBR stay unchanged. Cross-PID ordering intentionally changes.

HD forecast extends to 128 anchors / 2 seconds, 225-ms maximum
nominal prefetch (V653 200 ms), with an actual early-PCR phase check
at -230 ms. The +/-250-ms phase guard and 20-ms PCR cadence policy
remain unchanged. No automatic relaxation or indefinite correction.
If the guard trips, both experimental scheduling paths stop until
restart; existing placeholders are still retired correctly.

Logs add deadline_scheduler=1, audio_priority_packets,
audio_priority_max_distance (original TS packet positions).
Existing PES/DTS and phase diagnostics remain. Neither a full T-STD
scheduler nor proof of receiver-buffer compliance. Audio not yet
produced cannot be prioritized, and a physically infeasible HD burst
can still trip the guard. Real network/decoder verification required.
Unit test checks audio deadline selection, per-PID order, wrap,
invalid PES, discontinuity, and multiple audio PID exclusion.
Integration fixture checks actual pacer packet bytes/order, PCR
cadence, and late audio in a feasible synthetic stream; run in CI.
