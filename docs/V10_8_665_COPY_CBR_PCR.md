# V10.8.665: Copy CBR PCR normalization (opt-in)

Baseline: V664. Target: distribution server SD stream-1785841337093, SRT 9000, CBR 4500 kbit/s. Clean 15-minute source PCR arrival maximum 53.0 ms and outgoing 37.5 ms. About 29.7 original PCR/s. HD already meets 25-ms arrival goal.

Set DVBSTREAMER5_COPY_CBR_PCR_STREAM_IDS=stream-1785841337093 in the selected instance environment. Default off. Applies only to non-transcoded observer-only CBR with source-PCR mode, not UDP-CBR sharing, VBR, HD not selected, or transcoded observer algorithms.

Buffer already-shaped datagrams for about 100 ms (43 datagrams at 4.5 Mbit/s). Once filled, one datagram out per datagram in. Inspect actual adjacent reference PCR output slots, retain original PCR, PTS, DTS, all useful packets, and CC. Replace only available NULL slots near equally spaced points; interpolation lies strictly between known source anchors. For 33-ms brackets one midpoint yields roughly 16–17 ms. Skip if no suitable NULL, bracket already released, discontinuity/CC/TEI invalidates bracket, phase discrepancy exceeds 5 ms, interval exceeds 60 ms or multiple PCR PIDs observed. No extrapolated clock through outage. Multi-PID guard prevents further insertion once observed; enable only known SPTS. No normative PCR accuracy or T-STD claim.

All protocols sharing the selected observer receive the added fixed latency. The VBR local test tile and unselected HD remain unchanged. Log START and STATUS inserted/skipped/mixed_pid; compare at least 15 minutes with baseline, then long test. Existing source PCR slope is not rewritten, so ±1 ppm is a measurement goal rather than guaranteed outcome.

Rollback: remove selected-instance environment override and restart only that service. Preserve original config and bundle. Do not deploy during unrelated long test. CI fixture checks wrap, original bytes, CC, no-NULL, mixed PCR PID, discontinuity and steady output count.
