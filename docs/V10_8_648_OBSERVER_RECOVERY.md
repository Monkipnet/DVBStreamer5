# V648 observer recovery

V647 confirmed concurrent late-clock reanchors on SD and HD. Cron
events examined finished about 30 seconds earlier. The cause of
the original stalls remains unknown; the external V647 output
capture used stale receiver ports and did not measure PCR.

For observer source-PCR mode only, account for short reanchors
(up to 500 ms, accumulated debt capped at 500 ms). Recover on
subsequent scheduled datagrams by shortening the nominal period
by at most 1/51 (2% scheduled rate increase). Retain the existing
normal late-wakeup policy. This is not a strict instantaneous
CBR cap; the existing short wake-up catchup can still bunch packets.
Long stalls abandon debt rather than attempt a prolonged burst.
Explicit startup reanchor clears debt. PCR and payload algorithms,
queue limits, WISI physical UDP clock, fixed-PCR mode, and SRT
fanout are unchanged. Recovered time is scheduler accounting,
not measured end-to-end PCR improvement. HD reservoir saturation
and root cause of pauses remain open.

Standalone tests cover 36 repeated stalls at 4.5 and 6.5 Mbps,
debt cap, large stall, reset. Existing pacer test adds simulated
integration cases. Verify CI and real three-hour capture before
calling the issue resolved.
