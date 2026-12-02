# ADR: Pre-Silicon Watchdog and SysConfig Artifact Boundary

## Status

Accepted for the HMC48200T Rev A pre-silicon platform.

## Context

The original C2000Ware code-start source disabled the watchdog before the
output-disabled smoke application ran. SysConfig device support also generates
generic `board.c` and `device.c` files that contain system-control operations,
even though the platform does not compile or link them. A source-only audit did
not prove that a future target still excluded those generated sources.

## Decision

- Use a project-owned minimal code-start branch that transfers directly to the
  C runtime and does not disable the watchdog.
- Configure and service a reset-mode watchdog during platform bootstrap using
  the internal watchdog clock dividers, without changing the MCU clock, GPIO,
  pinmux, ePWM, ADC, communication, or gate-enable state.
- Keep all physical output configuration blocked. The safe-state callback is a
  logical pre-silicon latch, not evidence of a driven GPIO level.
- Generate SysConfig device-support output only in the build directory. Do not
  compile or link `board.c`, `device.c`, or any generated SysConfig source.
- Verify every RAM and Flash target after linking: no GPIO/AIO mode may be
  selected in generated `pinmux.csv`, generated `PinMux_init` must be empty,
  and the final MAP must not contain generated initialization or output-driver
  symbols.
- Compile the common layer in function subsections and link smoke variants with
  unused-section elimination. The final smoke MAP must not retain the unused
  arm, start, or PWM-permission state-machine functions.
- Keep the SysConfig selector generic. SysConfig 1.28 rejects the exact
  `TMS320F280039C` part name; CMake separately verifies the F280039C target
  configuration. This remains a pre-flash blocker.

## Consequences

- The pre-silicon image has reset recovery rather than a permanently disabled
  watchdog, but no hardware timing or fault-recovery behavior is claimed until
  measured on a board.
- The artifact audit makes accidental linking of generated initialization code
  a target-build failure.
- The smoke target removes unreachable arm/start code as a second barrier; it
  does not replace the board-level condition that output control is unavailable.
- No GPIO safe-state writes are introduced because their MCU endpoints,
  polarity, and reset behavior remain unverified.

## Affected Areas

- `firmware/platforms/ti-c2000-f28003x/`
- `tools/`
- `verification/hmc48200t-rev-a-pre-silicon.md`
