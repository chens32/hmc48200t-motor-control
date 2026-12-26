# Changelog

## Unreleased

- Replaced the bilingual landing page with an English guide to the SDK, CCS ports and offline tests.
- Added the project-owned OL1 revision 2 source changes and an input inventory, separate from the SDK build.
- Added the Windows COM5 monitor for status, telemetry and explicit disarm requests, with offline protocol tests. No firmware image or motion controls are included in the monitor.

### 2026-12-02 — Public development bootstrap

- Imported the modular SDK snapshot at commit `89780241e4f21beecb6b5829420bafceb1d917cd` without its Git history.
- Preserved project-specific HMC48200T alpha.31 CCS source fragments separately from the compile-only SDK.
- Added public-repository README, contribution and security policies, safety boundaries, issue forms, provenance, and maintenance instructions.
- Added least-privilege CI with SHA-pinned official Actions and monthly Actions update proposals.

No firmware behavior, pin mapping, protection threshold, or hardware qualification is changed or approved by this publication.
