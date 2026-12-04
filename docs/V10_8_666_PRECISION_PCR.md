# V10.8.666 — Copy CBR Precision PCR Clock (experimental)

Baseline: V665 6871f8c009fd6339b4ebd5d9a395c1c270cfd7a6. V3 measured common maximum slot residual 7.155 ms HD and 1.435 ms SD after 53 minutes. This is not a certified PCR accuracy measurement.

Default remains V665. Opt-in only with DVBSTREAMER5_COPY_CBR_PRECISION_STREAM_IDS (comma-separated exact IDs), and existing V665 normalization eligibility. The clock processes the released, ordered CBR TS slots, including previously interpolated PCR. It uses CRC-valid single-program PAT/PMT proof and tracks the reference PID and its CC. It anchors to the first eligible PCR, computes absolute slot time at nominal CBR, and rewrites only the six PCR bytes within 10 ms of the original reference. No PES/PTS/DTS edits or packet moves. No extra packets or added buffer beyond V665.

Fallback is latched on excessive phase, missing PCR >60 ms, invalid TS, scrambled payload, loss/change of program proof, mixed PCR PID, reference CC discontinuity or source PCR reset. Once a correction has been emitted, flag discontinuity on the next valid reference PCR and retain original values thereafter. Restart the selected tile to rearm; automatic recovery is not implemented. Existing V665 midpoint insertion remains independent. A 10 ms bound does not prove decoder buffer safety. This is not a T-STD or TR101290 certification. Test on an isolated copy before production. Keep ongoing 24h V665 runs unchanged.

Log fields: precision, precision_active, precision_guard, precision_rewritten, precision_max_phase_us, precision_fallback_signals. Regression fixture in tests/test_copy_cbr_pcr_v665.cpp exercises opt-in clock, wrap, guard and invalid PSI; existing V665 tests remain.
