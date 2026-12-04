# V10.8.664 — PCR Deadline-Aware Scheduling and native defaults

Nightly V663: healthy HD, SD internal peak PCR gap ~342.5 ms, DTS loan blocks
during high useful rate, no sustained guard. SRT session mixing is a separate
capture issue.

Native transcoded observer CBR smoothing and native DTS guard default on
when the legacy environment selectors are absent. Explicit selectors
(including empty) retain legacy allowlist behavior. Non-transcoded,
fixed-clock, WISI and shared UDP exclusions remain. Native MP3 encoding
defaults to low delay (LAME reservoir disabled), with legacy exact selector
override. MP3 quality at the same bitrate may decrease. Direct VAAPI strict
HRD is already default since V656; existing overrides stay unchanged.

Optional early PCR on an idle slot at 15–20 ms before a complete native
bracket of >=150 ms transport duration. Does not displace useful media,
urgent audio or reserve repayment. Missed optional slots are not counted
as deferred regular PCR. Stale completed PES evidence may be substituted
only by complete current queued audio, open video and native-video bracket
proof at >=100 ms projected lead (normal proof 50 ms). Existing phase guard,
unsafe deadline veto, debt and queue limits remain. New counters
early_pcr_slots and fresh_deadline_loans. V663 recovery and failover unchanged.
Physical overload can still prevent PCR cadence; no guarantee of <=40 ms
until live validation. Tests cover selectors, stronger proof, and burst
fixture payload count; do not claim the exact overnight event is reproduced.
