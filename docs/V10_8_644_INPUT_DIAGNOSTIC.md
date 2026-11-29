# V644: live input-stage diagnosis (Linux)
No media data, tuning, CA algorithm, output, pacing, transcoding or queue limits changed.
Get the installed instance MainPID. As root create a mode 0600 regular
/run/dvbstreamer5-input-diag-PID.log and atomically publish a mode 0600
/run/dvbstreamer5-input-diag-PID.conf. Each line is:
`stream_id video_pid audio_pid pcr_pid` (decimal, verified from PMT).
Multiple services can be selected. Remove the conf to stop; the log stays.
Files must be owned by root or service user and accessible to the service.
No symlinks or group/other permissions. No restart to activate after installation.
Control is polled once per second on active data paths; maximum 4096 bytes.
Stage log records are single append writes into a separate file. Monitor size
and remove files after diagnosis. Windows does not support this control.
Stages: dvr_aligned (after framing, before jitter/fanout, selected PIDs in
full MPTS), shared_queue (after PID admission and queue), relay_pre_remap,
pre_ca, ca_manager (parallel-capable backend only), post_ca before transform.
Same monotonic 5-second bucket window_ms; partial first/last windows,
asynchronous delivery and reporting on next activity mean packet totals
need not match in one bucket. Compare over several buckets.
queue_peak_bytes samples depth after pop; dropped_chunks_delta observed
between consumer samples; wait_max_us consumer wait, not queue residence;
run_max_us callback duration. CA manager wait/run independent of ECM response.
same_cc counts repeated payload CC, not verified duplicates.
clear_pes/bad_prefix only configured clear media PUSI; short headers can
span packets, PTS reordering can be normal, PCR base at 90 kHz; PUSI
intervals are not frame cadence. No payload, CW, ECM, credentials or URIs.
If remapping changes PIDs, verify actual IDs before drawing conclusions.
No full PES reassembly, direct kernel pre-framer observation or bitstream
decode validation. No record when a stage has no activity.
CI test exercises selection and passive packet counters. Hardware test required.
