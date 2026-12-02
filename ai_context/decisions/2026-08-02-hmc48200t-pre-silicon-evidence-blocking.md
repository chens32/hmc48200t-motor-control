# ADR: HMC48200T Pre-Silicon Evidence Blocking

## Status

Proposed for hardware and firmware review. The restrictions are effective for
the HMC48200T Rev A pre-silicon binding until a later, reviewed interface
revision replaces them.

## Context

The 2026-07-16 read-only JLCEDA `Main` MCP audit recorded component pin
signatures and named-net labels. The 2026-07-15 ODB++, BOM, and pick-and-place
exports cross-check package pads and named nets. Neither source set proves all
end-to-end MCU paths, boolean polarities, power-on output levels, or external
connector semantics.

The original v1 draft mixed that limited evidence with concrete values for
some enable, chip-select, standby, and transmit output defaults. Although the
firmware already returned `false` for all configuration and output-control
availability calls, those values could be mistaken for established board facts
by a future caller.

## Decision

- Preserve v1 as the historical draft and introduce
  `hmc-if-hmc48200t-rev-a-pre-silicon-v2` as the active HMC48200T Rev A
  pre-silicon contract.
- Separate evidence quality from configuration permission in the board map.
  Package-pad/net-label records remain `design_derived_unverified` or
  `insufficient`; every signal's configuration status is `BLOCKED`.
- Record active-low/high behavior as `UNCONFIRMED` unless the canonical Main
  evidence directly proves it. Keep data, clock, and analog signals
  `NON_BOOLEAN` only as logical type, not as a configuration approval.
- Record every MCU-driven output's power-on safe level as `UNCONFIRMED`.
  Do not substitute a proposed software drive level for a proven electrical
  reset default. Inputs use `NOT_APPLICABLE`, which makes no claim about the
  electrical level present on the board.
- While a signal is blocked, its current safe failure state is
  `NO_CONFIGURATION`. Simulated snapshots and fault classifications remain
  available for host testing, but no board peripheral or output path may be
  configured from them.
- A nominal simulated input snapshot must not report `HMC_FAULT_NONE` while
  output control remains unavailable. After concrete input failures are
  checked in their existing priority order, it reports
  `HMC_FAULT_CONFIGURATION_INVALID`; this prevents an informational
  `safe_snapshot` event from being mistaken for board configuration approval.
- A later revision may clear an individual block only after a direct,
  pin-by-pin JLCEDA `Main` and connector review establishes the MCU endpoint,
  direction, polarity, power-on default, voltage domain, and connector
  semantics. Device-typical behavior, EVM/UMCL mappings, and ODB/BOM/PnP
  exports alone are not sufficient evidence.

## Consequences

- No HMC48200T signal is currently eligible for GPIO, pinmux, ePWM, ADC, SPI,
  CAN, SCI, eQEP, Hall, JTAG, or gate-driver configuration.
- The output-disabled smoke application remains unable to enter an armed or
  running state even when a host simulation marks every precheck valid.
- Host and static verification require the nominal board snapshot to surface
  the blocked configuration as `configuration_invalid`, while preserving a
  more specific bus, current, temperature, hardware, parameter, or command
  fault when one is present.
- Static contract verification rejects semantic promotion inside v2 itself:
  each signal must retain a design-derived or blocked MCU endpoint status,
  `UNCONFIRMED` output power-on default, `NOT_APPLICABLE` input default, and
  `NO_CONFIGURATION` failure state; each connector-facing signal also retains
  unresolved connector semantics.
  It also rejects any `MCAN_*` peripheral configuration call alongside the
  existing SPI, CAN, SCI, GPIO, ePWM, and ADC guards.
- The controlled first-board plan and blank execution record are CI-guarded:
  all nine planned steps must retain preconditions, measurement points, pass
  criteria, decision, stop/recovery, and raw-evidence fields. This guards the
  procedure without authorizing any hardware step.
- This is a safety and interface-semantics change. It requires the v2 contract,
  updated module registry/reference documents, board-map tests, static checks,
  a clean target build, and human review before merge.

## Affected Areas

- `interfaces/hmc-if-hmc48200t-rev-a-pre-silicon-v2.yaml`
- `firmware/boards/hmc48200t-rev-a/`
- `firmware/tests/host/test_hmc_hmc48200t_rev_a.c`
- `tools/verify_pre_silicon_platform.py`
- `modules/integrated-drives/hmc-drive-hmc48200t-rev-a/`
- HMC48200T Rev A pre-silicon verification records
- `verification/hmc48200t-rev-a-first-board-test-plan.md`
- `verification/hmc48200t-rev-a-first-board-test-record-template.md`
