# V659 — bounded adaptive PCR reservation
V658 SD had 1295 deferred budget slots, no unsafe/anchor/clock refusals.
At 15:21:19 the internal gap reached 52.264 ms and network 52.6 ms.
Keep the existing PCR algorithm and normal reserve. If the normal reserve
fails and a useful packet would occupy the slot, default to a bounded
loan on the existing selected native DTS-guard observer path only.
Requires measured rate <= target + 75.2 kbit/s, queued bytes < 2 MiB,
both completed PES tracks with historical minimum end lead >=100 ms,
no late PES, native two-anchor bracket fits at the next slot, and the
existing PCR clock and deadline guards. Unknown conditions fail closed.
Maximum outstanding 16 extra slots, repaid one per actual NULL slot
while media queued and smoothing active. No input packet is discarded,
no extra datagram or target bitrate change. Sustained overload can
exhaust credit and return to original deferral. This is a conservative
transport estimate, not a full decoder buffer proof. Neither PCR
smoothing nor native DTS guard is broadened to previously unselected
streams. WISI, fixed-PCR, VBR, copy mux, HRD and MP3 settings unchanged.
Opt-out per stream: DVBSTREAMER5_DISABLE_OBSERVER_ADAPTIVE_RESERVE_STREAM_IDS
(comma-separated exact IDs). Log adaptive_reserve, reserve_borrowed,
reserve_debt and split rate/queue refusals (rate takes precedence).
Field validation must check output gap, backlog, deadlines and guard.
