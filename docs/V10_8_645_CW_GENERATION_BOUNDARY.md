# V645: FastECM key generation boundary

V644 observation on icam: CC/TEI and queue losses were zero in the measured
windows, while post-CA media PES start prefixes failed intermittently.
This supports a CA payload integrity investigation but does not prove that
the exact defect below explains the entire live symptom.

Drain old-generation residual lanes for the entering parity before
activating its pending key; clear obsolete pending state when a newer direct
install supersedes it. Treat a changed ECM mode as a change even if the
received CW bytes are unchanged. Do not alter parity/ECM selection, network
timing, reader settings or buffer sizes. If a drain does not complete, leave
the arriving packet scrambled rather than replacing the key over queued
lanes. The existing Irdeto path remains unchanged. Retain V644 diagnostics.
The optional CA diagnostic log includes fast_boundary_drained_packets
(count only, no sensitive material).

The synthetic C++ regression exercises both parities, empty/partial tails,
drain failure, stale pending state, ECM mode and service isolation.
It tests production lifecycle helpers, not a real CA server or the cipher.
Real on-air verification is required. Compare V644 input diagnosis for
bad_prefix, scrambled, CC, TEI, queue drops, wait/run latency and visual
quality. No change to outputs, transcoding, timing or tuner settings.
