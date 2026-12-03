# V661 — bounded dynamic native observer PCR reserve
V660 SD archive 2026-12-03: 12567 to 16737 deferred attempts, all 4170
additional refusals attributed to the rate estimate. Historical minimum
audio lead 98.736 ms; adaptive loans grew 450 to 686. No new credit,
queue or DTS refusals during the archived period. Network maximum
344.8 ms; internal lifetime maximum 397.808 ms.
V661 preserves the normal V652 reserve and NULL insertion path.
The existing adaptive native DTS-guard path no longer vetoes a known
rate solely because it exceeds target +75.2 kbit/s. The loan is bounded
by min(128 slots, floor(40 ms of physical transmission), strict headroom
below 2 MiB); the headroom applies to additional slots beyond existing
debt. Project additional delay against the V660 queued audio, open
video and native next bracket checks; halve the candidate if necessary.
Require the V660 recent PES checks and unchanged PCR/deadline guards.
No extra datagrams, no source packet discard, no timestamp changes.
Repayment remains on actual NULL with queued useful media. No guarantee
under sustained overload, missing lookahead, discontinuity, or insufficient
DTS margin; estimates are not a full decoder buffer model.
New logs: reserve_peak_debt, reserve_last_limit (last evaluated plan),
reserve_rate_bypassed (successful adaptive insertion above old ceiling),
reserve_peak_estimate_bps (at adaptive attempts), reserve_estimate_bps
(current raw source PCR-derived EWMA). reserve_rate_blocked now counts
unknown estimate or invalid target; legacy deferred_rate retains its meaning.
Legacy reserve helper API and V659/V660 unit tests retained.
No new settings; existing adaptive opt-out retained. WISI, VBR,
encoder, mux, SRT, HLS unchanged. In-place adaptation-field PCR insertion,
guard recovery after source outage, and monitor socket split deferred.
