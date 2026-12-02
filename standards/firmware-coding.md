# Firmware Coding Standard

This standard will evolve with the chosen MCU and toolchain.

## Current Rules

- Keep hardware access behind platform or board layers.
- Avoid hidden global configuration for safety-critical thresholds.
- Use explicit units in parameter names or metadata.
- Treat calibration values as data, not hard-coded incidental constants.
- Document assumptions in board config, not in generic control code.

## Required Review

Firmware PRs that touch protection, calibration, startup, shutdown, board bindings, or current/voltage limits require hardware-aware review.

