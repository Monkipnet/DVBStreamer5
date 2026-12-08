# V10.8.676 — UDP-VBR source PSI by default

Default UDP-VBR output-side PAT/PMT repetition is disabled for every stream.
Source PCR/PTS/DTS pacing and original PSI remain unchanged at the worker.
CBR PSI repetition (40 ms target when NULL slots exist), Source PCR CBR,
and Billing LAN allowlists from V675 are unchanged.

Optional comparison: DVBSTREAMER5_VBR_PSI_REPEAT=1 restores V675 VBR
repetition; DVBSTREAMER5_VBR_NO_PSI_REPEAT_STREAM_IDS still vetoes exact
selected stream IDs when opted in. DVBSTREAMER5_UDP_PSI_REPEAT=0 remains
the global emergency off switch for CBR and VBR. No installer edits operator
environment overrides. A service restart is required for changed environment.

Expected VBR sender log: psi_repeat=off, psi_pat_inserted=0,
psi_pmt_inserted=0. This is an A/B candidate, not proof of VECTOR receiver
compatibility or absence of PCR modifications in upstream remuxing.
Test one channel in a maintenance window; retain working CBR Source PCR
as fallback. Check source PAT/PMT intervals, CC, PCR gaps, UDP pacing,
receiver audio/video, and long-term stability before wider deployment.
