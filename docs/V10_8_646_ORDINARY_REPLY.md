# V646: absent reply half in ordinary VideoGuard path

The V645 runtime log for CAID 098D does not show the ICAM MODE announcement.
This is evidence for investigating the ordinary path, not proof of the mode.
Unlike the FastECM path, the ordinary path installed all-zero reply halves
and marked the slot valid. Ignore an absent half for ordinary VideoGuard
without overwriting the previous slot. A wholly empty reply no longer
marks that ECM signature as successful; a nonempty half can do so.
Keep other CA families, FastECM, queue policy and outputs unchanged.
A rate-limited metadata-only ZERO HALF IGNORED message indicates when
the guard actually runs. No CW bytes or request content are logged.
Synthetic regression covers absent/present halves, not live CA responses.
The cause of the observed 35-second cycle remains unproven.
