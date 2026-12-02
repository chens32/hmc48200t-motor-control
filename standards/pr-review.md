# Pull Request Review Standard

PRs are the merge gate for `main`.

## Required PR Answers

- What changed?
- Which modules, interfaces, kits, or firmware layers are affected?
- Did the change affect safety or protection?
- Did the change affect sampling, calibration, or parameters?
- Did the change affect compatibility?
- What verification was run?
- What remains risky or unverified?

## Required Reviews

- Interface changes: hardware and firmware.
- Power board changes: hardware and firmware.
- Firmware board bindings: firmware and hardware.
- Kit release changes: hardware, firmware, verification, and release manager.
- Safety/protection changes: core and verification.
- Manufacturing changes: manufacturing.

## Rules

- All review conversations must be resolved before merge.
- Stale approvals should be dismissed when new commits change the diff.
- The final pusher should not be the only approver.

