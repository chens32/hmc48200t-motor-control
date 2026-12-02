# HMC48200T Rev A First-Board Controlled Test Plan

## Status and Boundary

Status: planned, not executed. This plan applies only after a Rev A board has
been assembled from the reviewed source design and the output-disabled
pre-silicon firmware baseline has passed its host and target builds.

It does not authorize motor connection, PWM, gate enable, closed-loop control,
or high-current testing. Every test begins with output control unavailable and
ends in the safe state.

## Common Preconditions

- Record the assembled-board revision, BOM/export hashes, firmware commit,
  instrument serial numbers, and operator.
- Use a current-limited DC source, isolated measurement equipment where
  required by the lab procedure, and an accessible input disconnect.
- Keep the motor and any external load disconnected until a later approved
  test phase.
- Use the released schematic to identify the exact bus, low-voltage rail,
  ground, JTAG, driver-fault, and analog test points. Do not infer connector
  pinouts from this document.
- Treat P301 as blocked until a direct Main/P301 review confirms its orientation,
  reference-voltage behavior, reset/RTCK-related nets, and approved probe
  compatibility. A matching 2x7 mechanical form factor is not sufficient.
- Do not treat a default TI Debug Server attachment, including `connect(false)`,
  as a no-side-effect operation. The F280039C default target configuration can
  execute GEL startup actions. Follow the reviewed procedure required by the
  [target debugger startup ADR](../ai_context/decisions/2026-08-01-hmc48200t-target-debugger-startup-boundary.md).
- Before any target action that can reset the MCU, record the physical
  `BOOT24` and `BOOT32` levels at reset, the applicable OTP/emulation boot-mode
  condition, and whether Flash can contain an unknown image. Under the factory
  F280039C BootROM mapping, `BOOT24=1` and `BOOT32=1` select Flash boot; this
  is not a no-run state. An unverified boot configuration or unknown Flash
  contents blocks the target-reset step.
- Stop immediately for unexpected supply current, an unexpected low-resistance
  reading, visible damage, smoke, smell, or component temperature rise.

## Required Record for Every Step

- Use the blank
  [first-board test record template](hmc48200t-rev-a-first-board-test-record-template.md)
  for every executed step. Do not replace it with an unstructured pass note.
- Record the test target, source voltage and current limit, instrument setup,
  measured values, pass/fail result, and operator decision.
- Retain the relevant DMM log, scope capture, debugger log, or photograph as
  raw evidence; a written pass statement alone is insufficient.
- Record the shutdown reason and the conditions used before any fault clear.

## Controlled Sequence

| Step | Preconditions | Measurements and pass criterion | Stop and recovery action |
| --- | --- | --- | --- |
| 1. Design and assembly review | Source revision and fitted BOM are recorded. | Confirm component orientation, solder bridges, connector orientation, copper-bar attachment, and no visible damage. | Do not power the board; correct or document the assembly discrepancy. |
| 2. Unpowered continuity | Step 1 passed; all sources disconnected. | Measure bus-to-ground, phase-to-bus, phase-to-ground, and each reviewed low-voltage rail-to-ground. Compare readings with the released schematic and expected capacitor charging behavior. | Stop on an unexpected near-short or inconsistent phase reading; inspect before re-measurement. |
| 3. Limited bus and precharge | Step 2 passed; motor remains disconnected. | Apply only the reviewed minimum operating bus voltage with current limiting. Record source current, precharge input/output voltage, and component temperature. Pass only when the observed sequence matches the approved schematic calculation and no abnormal heating occurs. | Disconnect input; do not increase voltage or current until the discrepancy is resolved. |
| 4. Low-voltage rails | Step 3 passed. | Measure each MCU, driver, and transceiver supply rail at its released test point. Pass only when every rail is within the selected component data-sheet range and the reset/default states remain safe. | Disconnect input and diagnose the rail or load before continuing. |
| 5. JTAG, reset, and MCU clock | Step 4 passed; direct Main/P301 review, approved probe, a reviewed target-access procedure that enumerates debugger startup side effects, and a boot-state/Flash-risk record are available. | Confirm the P301-to-probe orientation, reference voltage, BOOT24/BOOT32 reset levels, and Flash-execution risk before attaching the probe. Then confirm reset behavior, device identification, debugger halt, and the selected MCU clock source/frequency through the approved debugger status or reviewed clock test point, without programming persistent parameters. | Remove probe and input power if header orientation, target voltage, boot condition, reset, identification, clock behavior, or debugger startup behavior is abnormal. Physically cycle target power before any further observation. |
| 6. Output-disabled firmware | Step 5 passed; exact RAM firmware artifact recorded. | Load only the output-disabled RAM smoke image through the debugger; do not program Flash. Scope reviewed GDRV_EN and each proven PWM endpoint to confirm the safe default level. | If any gate-enable or PWM activity is observed, disconnect input and treat as a release-blocking safety failure. |
| 7. Driver fault and SPI | Step 6 passed and the source-design review has proven SPI clock and all driver endpoints. | Verify fault indication changes only while output control remains unavailable; perform read-only driver SPI checks with no motor attached. | Stop on failed fault behavior, unexpected gate activity, or SPI mismatch; no workaround pin remapping is permitted. |
| 8. Fault response and clear | Step 7 passed; hardware fault behavior and clear authority have been reviewed. | Assert and release only the approved fault stimulus. Confirm that output remains disabled, the first fault is retained, and no clear occurs before the stimulus is inactive and an explicit clear condition is met. | Stop if a fault is masked, clears automatically, or any output transitions; retain the raw evidence for review. |
| 9. Analog and feedback baseline | Step 8 passed and ADC/connector mappings have been reviewed. | Record zero-input ADC offsets, rail-referenced sense values, and passive Hall/eQEP input states. No calibration constants are committed in this phase. | Stop on clipping, out-of-range values, or undefined input polarity; return mapping to blocked status. |

## Exit Gates

- Passing this plan proves only controlled low-risk bring-up evidence.
- Any unproven PWM, SPI, ADC, connector, or protection endpoint remains
  blocked in the board binding.
- A separate human-approved plan is required before open-loop PWM, motor
  connection, current calibration under load, or any 50 A / 200 A claim.
