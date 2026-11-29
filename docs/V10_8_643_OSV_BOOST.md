# V10.8.643 — scoped OSV exception for vendored Boost

On 2026-11-29, V642 security audit job 141293007940 reported one medium
severity vulnerability (CVSS 5.3), CVE-2025-26803, with source
`third_party/boost` and ecosystem GIT. CodeQL and the malformed-input
regression passed. The scanner itself completed and the reporter failed
because fail-on-vuln is enabled.

The advisory concerns the HTTP parser of Phusion Passenger 6.0.21–6.0.25,
fixed in 6.0.26; it does not identify Boost as affected.
See https://osv.dev/vulnerability/CVE-2025-26803 and
https://github.com/phusion/passenger/commit/bb15591646687064ab2d578d5f9660b2a4168017.

Operator verification: `git ls-tree HEAD third_party/boost` at V637 returned
tree 4d9a8d3d0c42d77f534355856128a15abda9006b, no submodules,
Boost version 1.92, no Passenger/HttpHeaderParser filenames, and no matches
for Passenger-specific identifiers. GitHub comparison V637..V642 shows
no changes under third_party/boost or addition of Passenger files.
The observed finding is therefore treated as a vendored-source
misattribution, not a patch to Passenger or a general security exemption.
The exact upstream attribution mechanism has not been reproduced locally.

OSV 2.7.1 loads directory-specific config for directory sources
(internal/config/manager.go, normalizeConfigLoadPath). The exception
lives only in third_party/boost/osv-scanner.toml, names one CVE
(and scanner-recognized aliases), and expires on 2027-03-01.
No directory or other CVE is excluded. Recursive scanning,
fail-on-vuln, CodeQL and HTTP/shell regression remain enabled.
The security regression also verifies the Boost tree excluding only
the local exception file; changes require re-review, not automatic renewal.

No runtime CA, media, UI, or dependency changes relative to V642.
The V642 concurrency regression remains in the main Linux workflow.
