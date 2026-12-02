# HMC48200T Rev A First-Board Test Record Template

## Status and Scope

Status: blank template, not executed.

Use this record only with the controlled procedure in
[`hmc48200t-rev-a-first-board-test-plan.md`](hmc48200t-rev-a-first-board-test-plan.md).
It captures evidence after a real test; it does not authorize a test, hardware
configuration, target flashing, PWM, GDRV_EN, motor connection, or power
output. A blank field is not a pass.

## Document Control

| Field | Record |
| --- | --- |
| Record ID | `<record-id>` |
| Date and local time | `<date-time>` |
| Operator and witness | `<names>` |
| Board revision, serial, and assembly identifier | `<board-identity>` |
| Reviewed Main source fingerprint and dated export hashes | `<references>` |
| Firmware commit and RAM artifact SHA-256 | `<commit-and-artifact>` |
| Approved test-plan revision | `<plan-revision>` |
| Instrument model, serial, calibration status | `<instrument-list>` |
| Ambient conditions and ESD arrangement | `<conditions>` |

## Scope Gate

- [ ] The board identity and fitted BOM match the reviewed source design.
- [ ] The motor and all external loads are disconnected.
- [ ] An accessible input disconnect and current-limited source are installed.
- [ ] The initial source voltage and current limit are recorded below.
- [ ] All unproven PWM, SPI clock, ADC, connector, eQEP/Hall, and JTAG/P301
  endpoints remain blocked unless the plan's stated evidence gate is met.
- [ ] The test starts output-disabled and no step is used to claim 50 A / 200 A,
  thermal, overcurrent, or fault-shutdown capability.

If any gate is unchecked, enter `NOT STARTED`, record the reason, and do not
apply power.

## Common Source and Shutdown Record

| Field | Record |
| --- | --- |
| Source voltage setpoint | `<voltage>` |
| Source current limit | `<current>` |
| Input disconnect location | `<location>` |
| Initial output-control state | `output-disabled / <observed-state>` |
| Shutdown time and reason | `<time-and-reason>` |
| Re-energization authorization | `<name-and-condition>` |

## Raw Evidence Index

Store large files in controlled storage. Do not replace raw evidence with a
written pass statement.

| Evidence ID | Step | Type | File or controlled-storage link | SHA-256 or immutable reference | Captured by |
| --- | --- | --- | --- | --- | --- |
| `<E-001>` | `<step>` | `<DMM/scope/photo/debugger/log>` | `<location>` | `<hash-or-id>` | `<name>` |

## Step Records

For every step, record the exact instrument connection, measurement point,
limit, observed value, decision, and raw evidence ID. `PASS` is valid only if
the pass criterion from the controlled plan is met. Any unexpected current,
low resistance, heat, damage, smoke, smell, gate activity, or output transition
requires immediate shutdown and a `STOPPED` decision.

### Step 1: Design and Assembly Review

| Field | Record |
| --- | --- |
| Preconditions evidence | `<reviewed-revision-and-bom>` |
| Measurement points / inspection scope | `<orientation/bridges/connectors/copper-bars>` |
| Pass criterion | `<matches-reviewed-source-no-visible-damage>` |
| Observed result | `<result>` |
| Decision | `NOT STARTED / PASS / FAIL / STOPPED` |
| Stop / recovery | `<action-before-any-power>` |
| Raw evidence IDs | `<ids>` |

### Step 2: Unpowered Continuity

| Field | Record |
| --- | --- |
| Preconditions evidence | `<step-1-pass-all-sources-disconnected>` |
| Measurement points and instrument | `<bus-ground-phase-bus-phase-ground-rails-ground>` |
| Pass criterion and expected behavior | `<released-schematic-and-capacitor-charge-behavior>` |
| Observed values | `<values-and-units>` |
| Decision | `NOT STARTED / PASS / FAIL / STOPPED` |
| Stop / recovery | `<inspection-or-remeasurement-action>` |
| Raw evidence IDs | `<ids>` |

### Step 3: Limited Bus and Precharge

| Field | Record |
| --- | --- |
| Preconditions evidence | `<step-2-pass-motor-disconnected>` |
| Source voltage and current limit | `<values-and-units>` |
| Measurement points | `<precharge-input/precharge-output/source-current/temperature>` |
| Pass criterion | `<approved-schematic-calculation-no-abnormal-heating>` |
| Observed values and timing | `<values-and-units>` |
| Decision | `NOT STARTED / PASS / FAIL / STOPPED` |
| Stop / recovery | `<input-disconnect-and-investigation>` |
| Raw evidence IDs | `<ids>` |

### Step 4: Low-Voltage Rails

| Field | Record |
| --- | --- |
| Preconditions evidence | `<step-3-pass>` |
| Measurement points | `<mcu-driver-transceiver-rails>` |
| Pass criterion and component data-sheet range | `<range-per-rail>` |
| Observed values and reset/default state | `<values-and-state>` |
| Decision | `NOT STARTED / PASS / FAIL / STOPPED` |
| Stop / recovery | `<input-disconnect-and-rail-diagnosis>` |
| Raw evidence IDs | `<ids>` |

### Step 5: JTAG, Reset, and MCU Clock

| Field | Record |
| --- | --- |
| Preconditions evidence | `<step-4-pass-direct-main-p301-review-approved-probe-reviewed-target-access-procedure>` |
| Approved P301 orientation and reference voltage | `<evidence>` |
| BOOT24 / BOOT32 level at reset and measurement method | `<levels-and-evidence>` |
| Boot-mode qualification | `<otp-and-emulation-condition-or-not-verified>` |
| Flash execution risk | `<verified-safe-image / verified-blank / unknown-blocked>` |
| Measurement points | `<reset/debugger-status/clock-test-point>` |
| Pass criterion | `<identification-halt-reset-and-clock-result>` |
| Observed result | `<result>` |
| Decision | `NOT STARTED / PASS / FAIL / STOPPED` |
| Stop / recovery | `<remove-probe-and-input-power-action>` |
| Raw evidence IDs | `<ids>` |

### Step 6: Output-Disabled RAM Firmware

| Field | Record |
| --- | --- |
| Preconditions evidence | `<step-5-pass-exact-ram-artifact>` |
| Loaded artifact and debugger command log | `<artifact-and-log>` |
| Measurement points / scope probes | `<reviewed-gdrv-en-and-proven-pwm-endpoints>` |
| Pass criterion | `<safe-default-level-no-gate-enable-or-pwm-activity>` |
| Observed waveform or DC level | `<result>` |
| Decision | `NOT STARTED / PASS / FAIL / STOPPED` |
| Stop / recovery | `<disconnect-input-release-blocking-failure-record>` |
| Raw evidence IDs | `<ids>` |

### Step 7: Driver Fault and Read-Only SPI

| Field | Record |
| --- | --- |
| Preconditions evidence | `<step-6-pass-proven-driver-endpoints-and-spi-clock>` |
| Approved fault stimulus and SPI read transaction | `<method>` |
| Measurement points and instruments | `<driver-fault-status/gdrv-en/reviewed-spi-pins/scope-or-logic-analyzer>` |
| Pass criterion | `<fault-indication-changes-output-remains-disabled>` |
| Observed result | `<result>` |
| Decision | `NOT STARTED / PASS / FAIL / STOPPED` |
| Stop / recovery | `<stop-on-mismatch-or-gate-activity>` |
| Raw evidence IDs | `<ids>` |

### Step 8: Fault Response and Clear

| Field | Record |
| --- | --- |
| Preconditions evidence | `<step-7-pass-reviewed-fault-clear-authority>` |
| Fault stimulus and clear condition | `<method>` |
| Measurement points and instruments | `<fault-input/gdrv-en/reviewed-pwm/debugger-fault-record>` |
| Pass criterion | `<first-fault-retained-output-disabled-no-automatic-clear>` |
| Observed result | `<result>` |
| Decision | `NOT STARTED / PASS / FAIL / STOPPED` |
| Stop / recovery | `<retain-evidence-and-review>` |
| Raw evidence IDs | `<ids>` |

### Step 9: Analog and Feedback Baseline

| Field | Record |
| --- | --- |
| Preconditions evidence | `<step-8-pass-reviewed-adc-and-connector-mapping>` |
| Measurement points | `<zero-input-offsets/sense-values/passive-hall-eqep-states>` |
| Pass criterion | `<no-clipping-out-of-range-or-undefined-polarity>` |
| Observed values | `<values-and-units>` |
| Decision | `NOT STARTED / PASS / FAIL / STOPPED` |
| Stop / recovery | `<return-mapping-to-blocked-status>` |
| Raw evidence IDs | `<ids>` |

## Result and Follow-Up

| Field | Record |
| --- | --- |
| Highest completed step | `<step-number>` |
| Overall result | `NOT STARTED / INCOMPLETE / PASS / FAIL / STOPPED` |
| Open findings and owner | `<finding-and-owner>` |
| Hardware configuration still blocked | `<yes-no-with-rationale>` |
| Next action requiring human approval | `<action>` |
| Reviewer acknowledgement | `<name-date-or-not-applicable>` |

Completing this record is controlled low-risk bring-up evidence only. It does
not make the board firmware-supported, compatible, release-approved, or safe
for PWM, a motor, load current, or operation beyond the approved next phase.
