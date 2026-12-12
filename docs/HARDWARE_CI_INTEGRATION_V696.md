# DVBStreamer5 V10.8.696 — main integration candidate

Base comparison at preparation: main 05370a2cc15df0af5e969a0969d9e34ad6723ead,
V695.1 a2a0262ec877a1cb16aa8af1910376579227187a, 168 commits ahead, 0 behind, 33 changed files.
Do not merge based on this historical comparison alone; repeat against current main.

## Acceptance gates
- Hardware CI regression, full application CTest, and native media core CTest.
- Selected existing main workflow regressions for T2-MI, terrestrial/satellite
  configuration, UDP, PCR guard and CBR recovery, WISI, HLS, UI and updater.
- Actual binary legacy configuration/Billing compatibility.
- Portable checksum, extraction and isolated two-instance HTTP tests.
- Named systemd installation, update, conflict rejection and scoped removal.
- All jobs on the exact candidate commit must pass before consideration of merge.
  A portable artifact alone is not proof that the separate media-regression job passed.

## Limitations
No physical DVB hardware, real CAM or sustained live transport measurements in CI.
CI+ authentication remains unimplemented. Main is not changed by this branch.
No live deployment or stable publication is authorized by software checks alone.
