# MotorControl SDK Reference Plan

## Scope

The C2000Ware MotorControl SDK Universal Motor Control Lab (UMCL) may be used
as external reference material for F28003x motor-control behavior. It is not
copied, linked, vendored, or modified in this repository.

The project-owned SDK remains responsible for its own source, build, tests,
board bindings, calibration, and safety behavior.

## Reference Rules

- Do not copy UMCL source, projects, SysConfig files, generated output, EVM
  board maps, compiled libraries, or configuration macros into this repository.
- Do not include a MotorControl SDK header or library from firmware/common/.
- Do not derive HMC48200T PWM, ADC, trip, gate-enable, fault, or calibration
  values from an EVM reference without source-design review.
- Record any studied behavior using SDK version and logical reference location,
  for example solutions/universal_motorcontrol_lab/f28003x; do not record a
  machine-local installation path.
- Independently author project code and cover each adopted behavior with a
  project-owned test or hardware verification note.
- Any future exception to this policy requires human approval, licensing review,
  provenance, a new ADR, and compatibility evidence.
- Repository validation rejects common imported UMCL directory names, but it
  cannot prove that renamed or manually copied content is absent. Provenance
  records and code review remain required controls.

## Toolchain Profiles

### Project Platform Baseline

Use the project-owned F28003x platform profile for target firmware:

- C2000Ware 26.01.00.00
- C2000 CGT 25.11.1.LTS
- SysConfig 1.28.0

This profile has no MotorControl SDK dependency.

### UMCL Reference Profile

Use only outside this repository when reproducing or studying the reference:

- MotorControl SDK 5.04.00.00
- its bundled C2000Ware 5.04.00.00
- the F28003x reference project requests C2000 CGT 22.6.0.LTS

The requested 22.6.0.LTS compiler is not installed locally. Do not substitute
the project platform profile and claim the UMCL reference is validated.

## Revised Implementation Plan

### Phase 2A: Reference Boundary and Toolchain Gate

1. Keep the two toolchain profiles separate in build documentation.
2. Install or otherwise obtain the requested reference compiler only when an
   external UMCL reproduction is required.
3. Create a reference behavior matrix for state flow, current-sampling timing,
   DRV8353 SPI semantics, fault handling, position feedback, and CAN behavior.
4. Store only project-authored notes and test criteria in this repository.

Exit gate: the reference scope is documented; no UMCL files exist in the
repository; no platform or board is described as supported.

### Phase 2B: Project-Owned F28003x Platform

1. Create the C2000Ware 26.01 target build with a project-owned linker setup.
2. Add project-owned startup, clock, watchdog, timebase, and interrupt code.
3. Create a minimal project-owned SysConfig source with no inverter outputs.
4. Build an output-disabled platform-smoke application.

Exit gate: a project-owned F28003x ELF builds reproducibly and has no board
binding, PWM output, gate enable, or UMCL dependency.

### Phase 3: HMC48200T Rev A Binding

1. Extract the actual MCU pin, ADC, SPI, fault, trip, communication, and
   feedback mapping from HMC48200T source design data.
2. Create an HMC-specific board configuration and independent SysConfig source.
3. Implement a bringup-safe application that keeps outputs disabled while
   checking supply, fault, communication, and ADC conditions.

Exit gate: bench evidence shows deterministic safe startup and fault reporting;
no motor PWM is enabled.

### Phase 4: Project-Owned FOC Profile

1. Implement or select project-owned FOC interfaces in firmware/common/.
2. Use UMCL only to compare documented behavior and test scenarios.
3. Add board-specific sampling, PWM, DRV8353, and trip behavior only after
   hardware review.
4. Complete open-loop testing before any closed-loop motor test.

Exit gate: all current, voltage, fault, calibration, and startup constraints
have project-owned verification evidence.

## Explicit Non-Goals

- No direct UMCL build import.
- No UMCL code copy or library link.
- No automatic translation of EVM settings to HMC48200T.
- No FOC release or compatibility claim before board and motor verification.
