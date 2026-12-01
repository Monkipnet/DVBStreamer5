# V10.8.650 — adaptive source-PCR pacing for observed CBR

V649's SD output measured 15.844 ms PCR lag in its final uninterrupted
~161-minute epoch, no CBR reanchor. The HD observed-CBR queue reached 8 MiB
with 360 backpressure reports despite no SRT queue overrun. Logs alone do not
establish whether VBR estimation or genuine capacity/PCR-clock issues caused
that growth.

The old observer distributes useful slots using a 0.5-second PCR-rate EWMA,
updated at 250 ms intervals. It has no exact packet-to-PCR phase accounting.
The existing opt-in WISI source-timeline scheduler instead interpolates useful
packet positions between real PCR anchors.

V650 allows non-transcoded standalone observed source-PCR CBR to enter that
scheduler once the queued media exceeds 500 ms and a future PCR bracket is
available. It does not force startup buffering or rewrite PCR, PTS, DTS or CC.
A healthy low-queue observer retains the old packet-selection behavior.
The transition anchors once at the current output slot and remains active
until restart; it does not drain existing latency in a burst. Pruning old
anchors bounds retained history to the pending queue and two preceding anchors.
WISI, fixed-PCR, transcoded and VBR paths retain their previous policy.
The 8 MiB cap, physical bitrate, V648 recovery and V649 HLS isolation remain.
No extra log is emitted by the deadline worker. The producer reports the
activation once outside the queue mutex; backpressure adds estimator rate,
paced rate, over-target windows and active timeline.

This is a candidate root-cause correction, not a guarantee: a source whose
useful rate exceeds available transport slots, bad PCR or mismatched clocks
can still accumulate backlog. Test on real HD for at least three hours;
check SD against V649, physical packet gaps, useful continuity, timeline
activation, backpressure and SRT/HLS health. Synthetic tests use virtual time
and verify unchanged low-queue bytes plus HD VBR queue and PCR phase behavior.
No receiver-side validation is implied.
