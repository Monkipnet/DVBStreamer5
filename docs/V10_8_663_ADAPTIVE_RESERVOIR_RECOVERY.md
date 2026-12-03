# V10.8.663 — Adaptive Reservoir Recovery

Live V662 SD 2026-12-03: successful recovery after a roughly 25 s input outage, but queue collapsed from 1,145,860 bytes to 15–114 KiB. Original PCR lookahead starved repeatedly; at 15:13:35 a +433.696 ms phase was rejected and guard latched. HD unaffected. No observed DTS deadline violation before guard. The origin of the PES delivery jitter is not established.

For selected native DTS-guard observers only: sample healthy FIFO every ~250 ms with fast-rise/slow-decay estimate, freeze on outage. Restore learned bytes (floor 1.5 s of useful rate, ceiling 4.5 s or 4 MiB); wait up to 5 s on physical CBR slots, or release earlier once target and three source anchors exist. Timeout is visible; do not activate correction with less than half the target remaining. CBR NULLs continue while refilling. Healthy-path scheduling, DTS limits, reserve debt/accounting, PTS/DTS, useful payload, failover and WISI are not changed. Additional latency is limited to recovery, not a new steady-state buffer setting.

One retry per actual outage is permitted only for a positive rejected phase within ten minutes of recovery, low FIFO, recent missing-anchor evidence within ten seconds, and no actual unsafe deadline. Retry adds up to 500 ms target within the same caps. All normal guards remain latched; fresh native PCR and A/V deadline proof is still required. No automatic retry for a negative phase or actual unsafe deadline.

New fields: reservoir_target_bytes, reservoir_stable_bytes, reservoir_ready_bytes, reservoir_refilling, reservoir_timeouts, reservoir_retries. Existing cumulative max phase/gap and PES minima retain history.

CI adds paced producer arrival after drained 30 s outages, 640 ms delivery jitter, burst PES, repeated outage, both 4 and 5.3 Mb/s output clocks, byte-exact per-PID payload/PTS/DTS/CC comparison, reserve restoration, and deadline checks. Separate capacity assertion covers 250 KiB at 5.3 Mb/s and rejection at 4 Mb/s. The fixture is synthetic; live source/receiver, sustained large PES and failover recovery still require operational verification.
