# V649: isolate live mixed HLS/SRT CBR disk writes

On 1 December 2026, three simultaneous SD/HD reanchors coincided
with a DVBStreamer5 thread waiting in ext4 do_get_write_access.
Live capture identified writev to an HD HLS .ts segment, with
jbd2_journal_get_write_access in the kernel stack. The mixed
observeTransport callback calls HLS push before SRT push.

For non-archived main MPEG-TS HLS with SRT and observed CBR,
enqueue the unchanged data in a per-segmenter writer queue.
The existing segmenter, playlist, encryption and source-switch
logic run in the writer. The queue mutex is never held for file
I/O. Live statistics use atomic counters and a separate error
lock. Lifecycle stop drains and joins; source switch is ordered
and waits only in the lifecycle caller. HLS-only, archive, CMAF,
ABR routing, WISI and CA are not changed.

4 MiB including in-flight data and 4096 queued items cap storage.
If a slow or failed disk exceeds the bound, reject subsequent
HLS input and finalize accepted data where possible. No silent
middle-chunk skip and no waiting for disk in the media producer.
HLS requires restart after overflow; other outputs continue.
Stop/failover may still wait for disk on the lifecycle path.

Synthetic test blocks a fake writer, verifies bounded nonblocking
submission, drain, source-switch ordering, restart and error.
Full build and runtime verification remain necessary. This removes
a demonstrated disk wait from the shared media callback; it does
not prove all cross-stream stalls are eliminated.
