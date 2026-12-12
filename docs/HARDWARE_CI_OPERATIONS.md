# Experimental hardware CI operations (V10.8.695 RC1)

## Scope
Linux DVB CA_CI_LINK and ordinary EN50221 sessions only. CI+ authentication and protected content transport are not implemented. A discovered device, a matching CAID or an administrator-approved routing entry is not proof of hardware interoperability. Use authorized modules and subscriptions. No CA_RESET is issued by the worker.

## Commissioning
1. Keep the existing known-good installation and its instance-specific configuration backup.
2. Open Hardware CI / CAM in the authenticated admin panel. Inventory and compatibility reports are passive. Explicit slot probing opens the device and is for idle devices during maintenance only.
3. Start with one manually assigned authorized channel and a conservative capacity of one. Verify actual TS routing and output on the physical hardware before enabling automatic assignment or larger limits.
4. Save physical slot policy in hardware-ci-slots.json (beside the instance configuration). Changes require a planned service restart; saving does not restart the process. Do not mark routes allowed until physically verified.
5. Test authorized additional SIDs, duplicate consumers, stopping a single consumer, queue expiration, and complete shutdown.
6. In a maintenance window test removal/reinsertion. A shared physical CA descriptor may keep a failed slot quarantined while another slot remains active. Never forcibly reset neighboring slots.

## Diagnostics
The panel exposes current worker status, recovery and compatibility reports, bounded live history, hourly archived readiness, and grouped incidents. The archive hardware-ci-history.json is per instance, limited to 8 MiB, with up to 30 days retention (DVBSTREAMER5_CAM_HISTORY_DAYS). It represents observed time, not total server availability. Live incidents are process-local. Telegram alerts are opt-in through DVBSTREAMER5_CAM_TELEGRAM=1 and DVBSTREAMER5_CAM_ALERT_SECONDS (0–300, default 10), using existing configured Telegram settings. Never include credentials in a shared diagnostic report.

## Acceptance and rollback
Run the full CTest suite, verify the portable archive checksum, and validate on a non-production device before deployment. Monitor memory, descriptor count, TS continuity, and actual service availability during an extended load test. Unit tests are not hardware certification. A blocking kernel driver can delay detach or shutdown; do not force-release a tuner while CA ownership is uncertain. Restore the backed-up version and matching configuration in a maintenance window if acceptance fails.
