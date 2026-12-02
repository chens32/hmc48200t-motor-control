# Compatibility Standard

Compatibility is evidence-based. A combination is not supported because it looks plausible.

## Status Values

```text
incompatible
unverified
electrically_compatible
firmware_supported
bench_verified
motor_verified
release_approved
```

## Status Requirements

- `incompatible`: known mismatch or unsafe combination.
- `unverified`: no evidence yet.
- `electrically_compatible`: interface, voltage, current, isolation, and signal levels reviewed.
- `firmware_supported`: firmware profile and board bindings exist.
- `bench_verified`: powered and tested on bench without motor release approval.
- `motor_verified`: tested with target motor under controlled limits.
- `release_approved`: verified for stated limits and approved for release.

## Rules

- Only `release_approved` may be described as supported for external use.
- Compatibility records must link evidence.
- Interface, sensing, protection, calibration, or firmware profile changes require compatibility review.
- An integrated drive may be used directly in a kit. In that case, compatibility still covers external interfaces, firmware profile, operating limits, peripherals, and verification evidence.
