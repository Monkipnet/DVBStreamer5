# V657 — copy video / transcoded audio mux A/B
V656 low-delay SD reduced MP3 buffering but still showed a network
PCR gap of 86.8 ms over 900 s. HD 23.4 ms, no PCR reset.
The old mux permits a video-only sample up to 500 ms ahead after
350 ms queue age, even if the audio producer is still active.

Opt in using:
DVBSTREAMER5_COPY_AUDIO_MUX_STREAM_ID=stream-1795372716115

Only exact video=copy and audio=mp3/mp2/aac streams qualify.
When only video is queued, retain normal 150-ms lead. Beyond
150 ms and up to the existing 500-ms ceiling, allow the legacy
escape only if the sample has waited at least 350 ms AND the
audio producer has been idle for at least 500 ms. Wake at the
later deadline; no polling/spin, peer arrivals notify immediately.
Beyond 500 ms preserve legacy wait. Existing strict 150-ms
software decoder policy, startup/EOF, overflow/drop, other mux
routes, PTS/DTS, HRD, MP3 and CBR PCR algorithm unchanged.

Log normal/escape envelope, cumulative wait decisions (not unique
samples), idle releases and AV CLOCK TRACE for selected SD.
A bounded idle escape cannot guarantee continued video during
indefinite audio outage; existing hard ceiling is preserved.
Check queue growth, peer stalls, drops, PCR guard and receiver
continuity before enabling elsewhere. If adverse, remove selector
and restart only the affected service. Unit test covers policy
selection, deadlines, recent producer activity, escape and ceiling;
full pipeline/hardware validation remains separate.
