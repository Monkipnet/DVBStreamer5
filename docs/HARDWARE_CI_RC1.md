# DVBStreamer5 V10.8.695 RC1 — hardware CI acceptance

Experimental release candidate, not an assertion of physical CI compatibility.
CI+ authentication and protected transport are not implemented. Do not deploy
as a production replacement without hardware acceptance.

## Software gates
- All CTest groups and eight hardware CI regression programs must pass.
- Archive and extracted SHA256SUMS must validate.
- Extracted shell entrypoints must pass Bash syntax checks.
- Two separately configured extracted runtimes must start without tuners.
- CAM configuration, archive paths and panel sessions must stay independent.
- Saved policy must be loaded on next planned restart, without changing
  the other process.

## Installation acceptance (disposable systemd runner)
The named-instance lifecycle test verifies installation, update, port collision rejection,
manifest rejection, runtime removal with preserved configuration, and scoped purge.
It must run on a disposable GitHub-hosted runner, not an installed production host.

## Maintenance gates (not covered by the software smoke test)
- Back up existing runtime and each instance's complete configuration.
- On a disposable supported host install, update one named instance, and
  remove that instance with and without configuration purge.
- Verify remaining instances and their state are unchanged.
- Verify actual authorized CAM routing, multi-service capacity and hot-plug
  recovery with the physical driver. Test long-running stream continuity and
  resource usage before any rollout.
- Keep CI+ unsupported unless a vendor-authorized, compliant host and
  protected content path have been implemented and verified.

The RC build remains on its separate branch. No merge or stable release is
implied by a successful software run.
