# Project Memory

This repository treats motor-control development as a modular platform.

## Durable Principles

- Modules are reusable products.
- Interfaces are contracts.
- Kits are verified combinations.
- Integrated drives are valid single-board modules when control and power-stage functions intentionally share one PCB.
- Compatibility requires interface, electrical, sensing, protection, firmware profile, and verification alignment.
- Firmware must separate reusable control logic from hardware-bound board configuration.
- Hardware-bound firmware includes PWM mapping, ADC channels, sampling timing, protection thresholds, Trip polarity, calibration values, and startup/shutdown behavior.
- `main` is a protected stable line. All changes intended for `main` must enter by PR.
- Codex may prepare changes and open PRs, but safety, protection, interface, calibration, manufacturing, and release changes require human review.

## Current Repository State

- Governance scaffold plus the `hmc-drive-hmc48200t-rev-a` concept module and
  its output-disabled, compile-only HMC48200T Rev A F28003x pre-silicon
  firmware foundation.
- The HMC48200T binding records only design-derived package-pad/net-label
  evidence. The active v2 pre-silicon contract keeps every signal
  configuration-blocked and every MCU-driven output power-on default
  unconfirmed until a direct, pin-by-pin JLCEDA `Main` and connector review
  proves endpoint, polarity, voltage domain, and reset behavior. No peripheral
  configuration or hardware use is permitted.
- No released modules or kits yet.
- Compatibility records are empty until real modules are added.
