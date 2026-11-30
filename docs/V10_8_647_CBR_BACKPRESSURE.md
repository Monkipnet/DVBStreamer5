# V647: observed CBR warning storm and late-clock accounting

On 30 November the HD observer produced 538150 backpressure warnings
during a three-hour run. The SD SRT output had no reported queue
overrun but all three peers showed about 1.926 seconds of PCR drift.
The previous warning throttle was recreated for every TS packet.
Use one five-second warning gate per observer, capture queue values
under its mutex, and perform logging after releasing that mutex.
The wait rechecks stop and capacity. No queue policy is changed.

The existing observer compatibility clock reanchors on lateness
greater than 80 ms. Count these events and their cumulative lateness
in microseconds, report changed totals outside the queue mutex with
a five-second throttle. Explicit startup anchors are not counted.
This is measurement of discarded scheduling time, not absolute
end-to-end delay. No change to CBR timing, PCR/PTS/DTS, WISI clock,
buffer limits or SRT listener fanout. The root cause of the pauses
still requires runtime correlation. Test covers the warning gate.
