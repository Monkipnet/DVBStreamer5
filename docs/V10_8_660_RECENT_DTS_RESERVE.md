# V660 — recoverable native observer reservation
Night V659: SD audio lifetime minimum fell to 98.776 ms at 17:53:20.
Adaptive slots stopped at 646; max internal gap reached 400.064 ms.
Lifetime min statistics remain unchanged; admission uses the most recent
completed PES of each kind (last payload PCR age <=500 ms, lead 100–1000 ms).
A later healthy sample restores admission without restart. Open video
prefix, complete earliest queued audio timestamp group and native video
bracket must also fit; reject missing or malformed lookahead. FIFO
capacity checks reserve PCR overhead and 50 ms decode lead, not a T-STD
proof. Existing deadlineUnsafe latch, rate ceiling, 2 MiB cap, 16-slot
credit, NULL repayment, opt-out, CBR rate and all other paths unchanged.
Separate adaptive-denial counters: reserve_rate_blocked, reserve_queue_blocked,
reserve_credit_blocked, reserve_dts_blocked. Counters count attempts.
Source outage PCR reanchor and multi-socket monitor changes are deliberately
deferred: they need separate epoch/recovery tests. No claim of <=40 ms in
sustained overload or missing lookahead.
