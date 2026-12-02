# V658 — copy video / audio transcode mux enabled by default

The V657 policy is now default for video=copy and audio=MP3/MP2/AAC
(canonical lowercase codec names). No selector required.
Normal video-only lead 150 ms; legacy 500 ms ceiling after at least
350 ms queued and 500 ms audio producer inactivity. Existing strict
software decoder policy, startup/EOF, queue overflow, PTS/DTS, VAAPI
HRD, MP3 options, PCR scheduling and all other routes unchanged.
The V657 policy does not promise continuous output during a prolonged
audio outage. This default rollout was requested before V657 field
validation; check producer stalls, queue drops and network PCR.

Rollback controls, read at pipeline initialization:
- DVBSTREAMER5_COPY_AUDIO_MUX_EXCLUDE_STREAM_ID=<exact stream ID>:
  use the legacy policy for that stream, overriding any legacy opt-in.
- DVBSTREAMER5_DISABLE_COPY_AUDIO_MUX=1: disable the new default.
  The legacy DVBSTREAMER5_COPY_AUDIO_MUX_STREAM_ID can still opt in
  one eligible stream; remove that selector for a full rollback.

MP3 low-delay remains an independent experimental selector.
V657 diagnostic counters are unchanged. No UI changes.
