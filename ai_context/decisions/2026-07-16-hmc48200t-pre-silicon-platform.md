# ADR: HMC48200T Rev A Pre-Silicon Platform Boundary

## Status

Accepted for the pre-silicon phase only.

## Context

HMC48200T Rev A needs a repeatable F280039C firmware build before a board is
connected. The JLCEDA `Main` schematic is the canonical source. Dated ODB++,
BOM, and pick-and-place exports cross-check named nets and fitted parts; a
read-only Main MCP source audit completed on 2026-07-16 to add direct source
evidence. Neither source labels nor exports replace a full pin-by-pin
electrical review.

The board can drive a high-energy power stage. A compile-only platform must
not accidentally create a GPIO, ePWM, ADC trigger, or gate-enable path merely
to prove that the toolchain works.

## Decision

- Keep the HMC48200T Rev A binding data-only and mark mapped nets
  `design_derived_unverified`; explicitly block incomplete or ambiguous PWM,
  driver SPI clock, and eQEP/Hall mappings.
- Add an `output_control_available` precondition to the common arm path. The
  HMC48200T pre-silicon binding always supplies it as false.
- Build a project-owned F28003x target with C2000Ware `26.01.00.00`, TI C2000
  CGT `25.11.1.LTS`, and SysConfig `1.28.x`. The target must produce RAM and
  Flash ELF/MAP artifacts from a clean CMake directory.
- Keep the SysConfig source limited to device support. Generate its files only
  in the build directory and do not compile or link them into the smoke image.
- Limit the smoke application to bootstrap, safe-state entry, self-test, and
  watchdog service. It must not request arm/start or configure an output.
- Treat toolchain builds, host tests, and static analysis as pre-silicon
  evidence only. They do not establish `firmware_supported`, kit support,
  release approval, or permission to flash hardware.

## Alternatives Considered

- Infer all F280039C peripheral muxes from package pin names or UMCL/EVM
  projects. Rejected because it would turn incomplete evidence into a board
  configuration and mix incompatible SDK baselines.
- Produce only host tests. Rejected because it leaves compiler, linker, and
  minimal SysConfig integration unverified.
- Enable a simple PWM or driver SPI loopback for target smoke testing.
  Rejected because no physical board evidence or hardware safety review exists.

## Consequences

- The platform can be rebuilt reproducibly with locally supplied TI tool paths
  but remains output-disabled.
- CMake verifies that the supplied C2000Ware contains the
  `TMS320F280039C.ccxml` target configuration. SysConfig `1.28.x` still uses
  generic `F28003x_100PZ` metadata and reports F280037C, as does the
  C2000Ware F280039C `empty_sysconfig_100pz` example. Its generated output is
  not part of the target image and must be re-evaluated before any hardware
  configuration.
- A direct `Main` review, exact part validation, target bring-up, protection
  tests, and explicit human approval are required before real peripheral
  configuration or any state/status upgrade.

## Affected Areas

- `firmware/common/`
- `firmware/platforms/ti-c2000-f28003x/`
- `firmware/boards/hmc48200t-rev-a/`
- `firmware/apps/hmc48200t-pre-silicon-smoke/`
- `verification/hmc48200t-rev-a-pre-silicon.md`
