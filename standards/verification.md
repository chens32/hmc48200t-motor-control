# Verification Standard

Verification must leave enough evidence to reproduce or audit conclusions.

## Required Evidence

- Test target.
- Hardware revision.
- Firmware commit and version.
- Test setup.
- Limits used.
- Result.
- Raw evidence or link to raw evidence.
- Known limitations.

## Rules

- Passing a test without evidence is not enough for release.
- Failed tests must remain visible until superseded.
- Safety and protection tests require clear pass/fail criteria.
- A kit cannot reach `release_approved` without verification evidence.
- Integrated drives require the same power, PWM, ADC, protection, motor, and thermal verification as an equivalent control-board plus power-board combination.
