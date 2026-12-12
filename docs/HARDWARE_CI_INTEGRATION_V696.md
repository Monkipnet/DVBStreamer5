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

## V696.1 final software gate
The V696 run 49025825233 reported success for all eight hardware CI programs,
23 selected regression groups, and 26/26 native media core tests (5.75 seconds).
Full-build was still running when this checkpoint was prepared.
The V696 candidate comparison against main was 171 ahead, 0 behind, 34 changed files.

V696.1 separates staging from candidate publication. The integration-gate job
requires successful completion of all three test jobs, fetches current main,
checks that main is an ancestor of the exact candidate commit, downloads the
staged archive from the same workflow run, and checks its SHA256 again. The
published candidate contains an integration report recording both commit IDs.
The staging artifact is not an approved candidate. This gate does not merge,
deploy, or certify hardware. Repeat the ancestry check immediately before any
later merge, because main can change after the gate runs.

## V697 main integration
The exact V696.1 commit fb2513bc637722f57c76bedb8028812a2235d8d5 passed all four jobs in run 49026119762: 55/55 application CTest, 26/26 native media tests, eight hardware CI programs, 23 additional regression groups, Billing HTTP, portable and named systemd acceptance, and the final ancestry/checksum gate. At integration preparation, main was 05370a2cc15df0af5e969a0969d9e34ad6723ead, 174 commits behind that tested candidate, with no divergent main commits. V697 changes the version and CI wiring only: the standard main workflow now builds the registered CAM stress executable, and the independent final gate also runs on main. New V697 runs must pass separately; physical CAM and CI+ qualification remain outstanding. No production service installation or external stable-site publication is implied.
