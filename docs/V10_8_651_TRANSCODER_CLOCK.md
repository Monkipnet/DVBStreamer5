# V10.8.651 — observed CBR and MP3 PCM timing

V650 overnight source logs show sustained SD observer backpressure followed
by a full video mux queue and 577100 reported video drops. Audio was still
being produced: the final stall reports audio producer idle 24 ms, but
input audio PTS 8351045825 and encoded audio PTS 8350651985 (4.376 s behind).
HD subsequently logged 802 backpressure warnings. The distribution server
did not report CBR backpressure. These are separate source-side problems.

* Enable the existing V650 adaptive PCR bracket scheduler for standalone
  transcoded observed CBR as well. Keep 3-second default startup, physical
  target, source PCR bytes, queue cap, fixed-PCR/WISI exclusions and HLS
  isolation. VBR, direct UDP paths and non-transcoded behavior are unchanged.
* MP3 previously anchored its PTS to the first PCM only and counted emitted
  frames forever. Track the actual normalized PCM sample position and
  source PTS anchors instead. Forward gaps >=50 ms split the next complete
  MP3 frame group at the corresponding sample position, not when delayed
  LAME bytes return. Preserve all MP3 frames, continuity of ordinary
  timestamps, missing-PTS fallback, and existing priming convention.
  Forward correction is scoped to MP3; do not rewind PTS on backwards
  jitter. Backwards source discontinuities are not solved by this policy.
* Do not relax the 150/500 ms mux lead guard or hide queue drops. The clock
  correction targets the observed audio lag, but true audio loss, decoder
  starvation, excessive bitrate and genuine clock resets still need recovery.
* No periodic PCR restamping/insertion yet: prove the bracket scheduling
  improvement before altering PCR against unchanged DTS/PTS. Large AUs
  exceeding physical TS capacity cannot be scheduled into a 40-ms interval.
  Logging serialization for the entire application remains separate work.

Regression: MP3 delayed output, 3 s source gap, 33-bit wrap, missing PTS,
backwards jitter and partial PCM. Observer tests exercise 4/5.3/6.5 Mbit/s
virtual timelines, compare source packets byte-for-byte, queue bounds and
PCR phase; they are not VAAPI/LAME hardware or actual network tests.

Deploy on monitoring-system only initially. Re-measure both HD and SD for
at least 3 h and overnight; look for MP3 PCM RESYNC, AV MUX DROP, peer stalls,
CBR timeline activation, backpressure, actual PCR arrival gaps and source
vs encoded audio PTS. Compare the same receivers, without stream restarts.
