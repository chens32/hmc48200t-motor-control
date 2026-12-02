# hmc-drive-48v-40a-beta-rev-a

`hmc-drive-48v-40a-beta-rev-a` is a beta integrated motor-control drive board.

## Purpose

- Universal single-board motor-control beta platform.
- 48 V nominal DC bus.
- 40 A RMS continuous phase-current target.
- Swappable sensor-feedback daughterboard concept for different motor feedback options.

## Current Status

```text
status: concept
release_stage: beta
verification: unverified
```

This module is not release approved. It must be treated as a design target until requirements, schematic review, bring-up, protection validation, motor testing, and thermal testing are complete.

## Confirmed Targets

| Item | Value |
|---|---|
| DC bus nominal voltage | 48 V |
| DC bus operating range | 24-60 V |
| Absolute maximum / hardware shutdown clamp | 70 V |
| DC bus continuous current | 25 A |
| DC bus peak current | 35 A / 10 s |
| Continuous phase current | 40 A RMS |
| Short-time phase current | 50 A RMS / 10 s |
| Current sense range | +/-100 A peak |
| Hardware over-current threshold | 120 A peak |
| MCU | TMS320F280039C |
| Current sensing | Three-shunt low-side |
| PWM frequency target | 16-35 kHz |
| Cooling | Case-conducted |
| Over-voltage runtime trip | 64 V |
| Under-voltage runtime trip | 18 V |
| Over-temperature trip | 110 C |

## Open Decisions

- Sensor-feedback daughterboard interface pinout and required signals.
- External connector set.
- Current sensing chain: shunt, amplifier, gain, bandwidth, ADC scaling.
- MOSFET and gate-driver part numbers.
- Hardware over-current implementation path.
- 70 V clamp and shutdown implementation.
- Case thermal path, materials, and test conditions.
- Bring-up limits and unlock conditions.

