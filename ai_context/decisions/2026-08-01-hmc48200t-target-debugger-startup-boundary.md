# ADR: HMC48200T Target Debugger Startup Boundary

## Status

Proposed for human review. The recorded restrictions apply operationally until
the review decides otherwise.

## Context

The default TI F280039C target configuration references an F280039C GEL
startup script. During an early controlled 3.3 V-only target connection,
calling the Debug Server API with `connect(false)` still produced GEL startup
output: RAM initialization, memory-map initialization, and DCSM initialization.
The local GEL source also calls a target reset during its connect handler.

The connection did not load firmware or program Flash, and the board was
power-cycled before the later JTAG integrity preflight. Nevertheless, it was
not a non-invasive read-only target attachment. Treating it as one would make
the first-board record misleading and could silently alter volatile target
state before a measurement is made.

## Decision

- Do not use the default TI Debug Server target configuration, including
  `connect(false)`, as a read-only or no-side-effect connection method for
  HMC48200T Rev A.
- Before any target-debug session, require a reviewed target-access procedure
  that identifies all startup scripts and target-side effects. The procedure
  must be approved together with direct `Main`/P301 connector evidence.
- Before any target action that can reset the MCU, record the physical
  BOOT24/BOOT32 levels at reset, the OTP/emulation boot-mode qualification, and
  whether Flash can execute an unknown image. Factory-default `1/1` selects
  Flash boot; it must not be treated as an output-disabled or no-run state.
- Allow a deliberately authorized `dbgjtag` IR/DR integrity scan only as a
  limited chain-level preflight. Record its exact command and stdout, and do
  not use it to claim target identity, reset behavior, clock operation, memory
  access, firmware execution, or peripheral readiness.
- After an unexpected or default-GEL target connection, remove target power and
  restore it physically before any later controlled observation. Do not use a
  debugger-issued reset or run command as the recovery action.
- Keep Flash programming, RAM-image loading, DSS peripheral access, SPI, ADC,
  PWM, `GDRV_EN`, bus power, and motor testing outside this decision and
  blocked by their existing source-evidence and human-review gates.

## Alternatives Considered

- Treat `connect(false)` as a GEL-free attach. Rejected because the observed
  connection still completed the default GEL startup sequence.
- Patch the installed TI target database or GEL file in place. Rejected because
  it creates workstation-specific debugger behavior, weakens reproducibility,
  and has not produced a valid reviewed target session.
- Continue with the default debugger configuration but avoid memory writes in
  the script. Rejected because startup GEL itself is already a target-side
  action and is outside the approved first-board test procedure.

## Consequences

- Device identification, debugger halt, reset behavior, clock verification,
  and all Debug Server access remain blocked until a reviewed procedure exists.
- A target-reset step is additionally blocked when boot selection or Flash
  execution risk is unverified.
- The 2026-08-01 JTAG result is retained only as an out-of-sequence integrity
  observation in the dedicated low-voltage preflight record.
- The controlled first-board plan now explicitly stops and requires a physical
  power-cycle if an unreviewed debugger startup action occurs.

## Affected Areas

- `verification/hmc48200t-rev-a-first-board-test-plan.md`
- `verification/hmc48200t-rev-a-low-voltage-jtag-preflight-2026-08-01.md`
- HMC48200T Rev A target bring-up procedures
