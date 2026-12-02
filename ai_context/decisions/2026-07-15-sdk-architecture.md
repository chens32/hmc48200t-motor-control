# ADR: SDK Architecture Foundation

## Status

Accepted for SDK v0.

## Context

The repository defines reusable control logic, MCU platform support, board
bindings, and applications as separate layers. No executable SDK existed, and
the first target is the TI C2000 F28003x family used by HMC48200T Rev A. The
SDK must make future MCU support possible without claiming compatibility before
it exists or allowing generic code to control hardware directly.

## Decision

- SDK v0 supports architecture portability and one planned target family:
  `ti-c2000/f28003x`. It does not claim support for a board, motor, or
  non-TI MCU.
- `firmware/common/` uses portable C99, static storage, explicit inputs, and
  no direct references to MCU headers, GPIOs, ADCs, PWMs, board IDs, or driver
  registers.
- `firmware/platforms/` owns SDK, compiler, startup, peripheral, and generated
  configuration integration for an MCU family.
- `firmware/boards/` owns the hardware revision-specific pin map, scaling,
  timing, trip, fault polarity, and calibration defaults.
- `firmware/apps/` selects an application profile and composes a compatible
  platform and board. Applications do not redefine board electrical limits.
- Dependencies flow from applications to boards and platforms, and from those
  layers to common code. Common code has no dependency on the other layers.
- The common state machine starts output-disabled and only reports PWM
  permission after explicit, caller-supplied prechecks. It does not enable a
  gate driver or PWM itself.
- CMake and CTest provide the initial host-test entry point. C2000 target
  builds will be added only after the platform and generated configuration
  sources are defined.

## Alternatives Considered

- Put C2000Ware calls directly in FOC and application code. Rejected because it
  prevents reuse and hides hardware behavior in reusable logic.
- Create multiple MCU ports before one target is validated. Rejected because it
  would create unsupported compatibility claims and untested abstractions.
- Start with board PWM code. Rejected because the HMC48200T pin, ADC, trip, and
  protection bindings have not yet been recorded from source design data.

## Consequences

- Early common code can be built and tested on a host without a connected drive.
- A new platform must implement the common platform contracts and add its own
  build configuration before it is described as supported.
- Board-specific safety behavior remains outside the common layer and requires
  hardware-aware review and verification.

## Affected Areas

- `firmware/common/`
- `firmware/platforms/`
- `firmware/boards/`
- `firmware/apps/`
- `firmware/tests/`
