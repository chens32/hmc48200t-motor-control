# HMC48200T Rev A Pre-Silicon Verification Record

## Scope and Result

This record covers the output-disabled HMC48200T Rev A firmware foundation.
It establishes host-test and compile-only evidence only. It does not establish
hardware operation, firmware support, kit compatibility, release approval, or
permission to flash a target.

| Item | Result |
| --- | --- |
| Portable common-layer tests | Pass |
| HMC48200T board mapping, fault, and peripheral-diagnostic host tests | Pass |
| Static source and target-artifact output-safety audit | Pass |
| Repository validator and validator unit tests | Pass |
| RAM ELF and MAP compile | Pass |
| Flash ELF and MAP compile | Pass |
| Main MCP source / ODB++ / BOM design cross-check | Complete, limited to source-label and package-pad evidence; JTAG/P301 remains blocked |
| Draft pre-silicon I/O contract | v2 complete, `draft_unverified`; every signal configuration-blocked |
| HMC48200T concept module record | Complete, `concept` only; no hardware support or capability claim |
| Controlled first-board test plan and blank execution record | Complete, neither executed |
| Hardware, probe, flashing, and motor test | One 3.3 V read-only JTAG IR/DR integrity observation is recorded separately; no controlled first-board step, reset, Flash, output, bus, or motor test was performed |

## Design Evidence Boundary

The canonical source remains the JLCEDA `Main` schematic for HMC48200T Rev A.
A read-only MCP source audit on 2026-07-16 in JLCEDA Professional v3.2.149
read all five Main pages and recorded their source fingerprints. It inspected
the U301/U401 component pin signatures, U302/U303/U304 transceiver pin
signatures, and named source-label segments for driver, sampling, CAN,
CAN-FD, and RS485 nets. The dated ODB++ and BOM identify the corresponding
package pads and part values. The full evidence boundary and source
fingerprints are in [the Main MCP audit](hmc48200t-rev-a-main-mcp-audit.md).

This is a source-label and package-pad cross-check, not an exported source
netlist or a pin-by-pin electrical proof. The data-only map remains
`design_derived_unverified`; it is not firmware support and cannot be used to
configure output hardware.

The following dated exports were used only for cross-checking:

| Artifact | SHA-256 |
| --- | --- |
| `odb++_pcb_2026-07-15.tgz` | `FB280EB3E7B68133E3E2A035300CF874260BC3C1CA0D5896A63CAF585A2CF7DE` |
| `BOM_Board1_main_2026-07-15.xlsx` | `2A4B88F423D77F13CE97A54524E9AF594F52DD70E6D296965CB736F26F4DFE43` |
| `PickAndPlace_main_2026_07_15.xlsx` | `698174390418947722D446DB004D26B0D363A25D003B8A2C81E4DC04879846CA` |

These exports cross-check the MCP source findings. They also reproduce the P301
JTAG TMS/TDI/TDO/TCK pad paths, but the canonical Main audit did not capture a
P301 endpoint inventory. Unnamed PWM paths, the ambiguous DRV SPI clock, shared
eQEP/Hall labels, JTAG/P301 connector semantics, and the external connector set
remain blocked.

The read-only export verifier makes the cross-check repeatable without storing
manufacturing artifacts in this repository. It validates the hashes, the
U301/U401/U302/U303/U304/P301 BOM and pick-and-place identities, footprints and
pin counts, ODB++ component identities, named ODB++ nets, and the relevant
U301/U401/transceiver/P301 pad-to-net relations used by the board map:

```powershell
python tools/verify_hmc48200t_design_exports.py `
  --hardware-root <directory-containing-the-2026-07-15-main-exports>
```

## Toolchain Baseline

| Tool | Observed version |
| --- | --- |
| C2000Ware | `26.01.00.00` |
| TI C2000 CGT | `25.11.1.LTS` |
| SysConfig CLI | `1.28.0+4696` |
| CMake | `4.3.3` |

The target CMake configuration consumes the C2000Ware root, CGT root, and
SysConfig CLI through cache variables. It stores no workstation installation
path. It rejects a C2000Ware metadata version other than `26.01.00.00`, a TI
compiler version other than `25.11.1`, a SysConfig version outside `1.28.x`, or
a C2000Ware install without `TMS320F280039C.ccxml`. SysConfig output is
generated only below the build directory.

Use a clean directory and the TI/CCS `gmake` executable:

```powershell
cmake -S . -B build/f28003x-verify -G "Unix Makefiles" `
  "-DCMAKE_MAKE_PROGRAM:FILEPATH=<TI-CCS-gmake>" `
  "-DCMAKE_TOOLCHAIN_FILE:FILEPATH=firmware/platforms/ti-c2000-f28003x/cmake/ti-c2000-f28003x.cmake" `
  "-DHMC_BUILD_HOST_TESTS:BOOL=OFF" `
  "-DHMC_BUILD_TI_C2000_F28003X:BOOL=ON" `
  "-DHMC_C2000WARE_ROOT:PATH=<C2000Ware-root>" `
  "-DHMC_TI_CGT_ROOT:PATH=<TI-CGT-root>" `
  "-DHMC_SYSCONFIG_CLI:FILEPATH=<SysConfig-cli-bat>"
cmake --build build/f28003x-verify
```

Use the quoted `-D` form above in PowerShell so the `.cmake` toolchain
extension remains part of a single CMake cache argument.

Expected outputs:

```text
build/f28003x-verify/artifacts/hmc_hmc48200t_smoke_ram.elf
build/f28003x-verify/artifacts/hmc_hmc48200t_smoke_ram.map
build/f28003x-verify/artifacts/hmc_hmc48200t_smoke_flash.elf
build/f28003x-verify/artifacts/hmc_hmc48200t_smoke_flash.map
```

## Latest Recorded Reproducible Execution

The later v2 evidence-blocking revalidation is recorded separately in
[the 2026-08-02 record](hmc48200t-rev-a-evidence-blocking-2026-08-02.md).
It supersedes the contract-semantics portion of this record while retaining
the same output-disabled and no-hardware-action boundary.

At `2026-07-18T00:32:01+08:00`, the following checks passed from new ignored
build directories on `codex/sdk-foundation` at commit
`2bc08442f0829d1adf609892a0108a4145bcf794`:

- `build/host-final-acceptance-20260717` configured and built successfully;
  CTest reported `2/2` host executables passing.
- `build/f28003x-final-acceptance-20260717` configured with C2000Ware
  `26.01.00.00`, CGT `25.11.1.LTS`, and SysConfig `1.28.0`, then generated both
  output-disabled RAM and Flash ELF/MAP artifacts. The post-build artifact
  verifier passed for each image.
- `python tools/verify_pre_silicon_platform.py`,
  `python tools/validate_repo.py`, and
  `python tools/verify_hmc48200t_design_exports.py --hardware-root
  <2026-07-15-main-export-directory>` all passed.
- `python -m unittest discover -s tools/tests` reported `11` passing tests.

This is compile and source-export evidence only. It did not connect a probe,
power a target, flash an image, configure a peripheral, or drive any output.

## Safety Boundary Checks

`tools/verify_pre_silicon_platform.py` checks that:

- the project-owned SysConfig source contains only C2000 device support;
- the firmware source tree contains no ePWM, ADC, GPIO output, pinmux,
  peripheral-clock, XBAR, CMPSS, SDFM, DAC, or direct-register configuration
  in C, C++, header, or assembly sources;
- the project-owned code-start and platform bootstrap preserve and configure a reset-mode watchdog;
- every target post-build invokes `tools/verify_f28003x_pre_silicon_artifacts.py`, which rejects a selected GPIO/AIO pinmux mode, a nonempty generated `PinMux_init`, generated SysConfig initialization symbols, or unused arm/start/PWM-permission symbols in the final MAP;
- every application source file contains no arm/start request and no `ARMED` or
  `RUNNING` state reference, and unused arm/start/PWM-permission code is removed
  from the smoke ELF; and
- the board binding always keeps signal configuration and output control
  unavailable; and
- the board-map validator rejects empty logical, net, MCU-function, or source
  evidence; requires every pre-silicon signal to remain configuration-blocked
  with a non-empty blocker; and requires any unconfirmed MCU-driven power-on
  default to remain `UNCONFIRMED`; and
- the draft `hmc-if-hmc48200t-rev-a-pre-silicon-v2` contract remains
  unverified, has no physical pinout, grants no configuration permission, and
  records every signal's current safe failure state as `no_configuration`; its
  static guard also rejects claimed MCU endpoint verification, concrete MCU
  output defaults, confirmed connector semantics, and `MCAN_*` peripheral
  configuration.
- the controlled first-board plan retains all nine ordered bring-up steps, and
  every blank execution-record step retains its preconditions, measurement
  points, pass criterion, decision, stop/recovery, and raw-evidence fields.

The smoke app invokes only platform bootstrap, safe-state entry, a safe-start
log event, self-test, and a watchdog service loop. The project-owned code-start
does not disable the watchdog; bootstrap services it, selects reset mode, and
uses the maximum predivider and prescaler without changing the reset clock.
Its board conversion forces
`output_control_available` false even when a simulated snapshot otherwise
passes every readiness condition. All mapped signal failure states currently
resolve to `no_configuration`; mock driver, communication, and feedback
diagnostics remain host-only observations and cannot configure a peripheral or
enable output. A nominal board snapshot reports `configuration_invalid`, not
an informational safe event, until output configuration is explicitly proven
and made available; a concrete simulated input failure retains its more
specific fault classification.

The host tests assert the complete 38-signal logical-name set and require every
record to retain both canonical Main-audit and ODB++ cross-check references.
They also cover unique known MCU package pads, evidence and configuration
status fields, unconfirmed MCU-driven output defaults, every mapped
no-configuration failure state, rejection of unknown map objects, blocked
signals including JTAG/P301, and simulated configuration, parameter, bus, current calibration,
temperature, hardware-fault, unsafe-command, and missing-explicit-enable
cases, including combined-fault priority. Parameter tests reject duplicate and
missing sets as well as invalid source and integrity state. SPI, CAN, RS485,
SCIA, eQEP, and Hall are represented as mockable
snapshot/status fields only; a false status is diagnostic-only until the
connector and runtime requiredness are reviewed, and cannot enable output in
this binding. Parameter sets also require an explicit source classification,
without defining persistence or transport encoding.

The clean verification build completed on 2026-07-16 and was repeated on
2026-07-17 with CTest reporting `2/2` passing host test executables. Both
target artifacts were identified as TI C2000, 32-bit executable ELF files by
`ofd2000`; the RAM image entry point is `0x00000000` and the Flash image entry
point is `0x00080000`. Generated `pinmux.csv` has no selected GPIO peripheral
mode.

## Human Review Gate

PR #5 is a pre-silicon baseline, not a hardware-support approval. Before it is
merged, a human reviewer must independently confirm all of the following from
the linked evidence and current branch contents:

- The canonical source is still the reviewed JLCEDA `Main` revision; dated
  ODB++, BOM, and pick-and-place files remain cross-checks only.
- Every unresolved PWM, SPI clock, connector, eQEP/Hall, and JTAG/P301 endpoint
  remains `BLOCKED` or otherwise unavailable for configuration; no EVM, UMCL,
  or device-typical behavior has been used to infer it.
- `signal_configuration_available()` and `output_control_available()` still
  return `false`, and unknown signal objects resolve to `no_configuration`.
- The pre-silicon application sources have no arm/start path or `ARMED`/`RUNNING`
  state reference, the target MAP audit remains clean, and the project-owned
  watchdog path does not alter GPIO, clocks, pinmux, or
  power peripherals.
- The clean host and TI build commands in this record have been rerun or their
  recorded evidence is accepted for this exact branch head.
- The first-board plan remains marked `planned, not executed`; no 50 A bus,
  200 A phase, thermal, overcurrent, or fault-shutdown capability is claimed.

Approval of this PR authorizes only merger of the output-disabled pre-silicon
baseline. It does not authorize target flashing, Debug Server/DSS attachment,
peripheral configuration, PWM, GDRV_EN, motor connection, or any power test.
The separately authorized `dbgjtag` chain scan remains non-gating and does not
authorize any further target action. Those actions remain subject to the direct
source review and the controlled first-board plan.

## Known Limitations and Required Follow-Up

- Obtain an authoritative source netlist or complete a pin-by-pin
  `Main`/connector review before any mapping is used to configure hardware.
  The MCP source audit does not resolve the PWM paths, the DRV SPI clock
  ambiguity, eQEP/Hall connector semantics, or P301 JTAG header semantics.
  The JLCEDA netlist verifier timed out on the Control and Driver pages during
  this audit.
- SysConfig `1.28.0` exposes the generic `F28003x_100PZ` selector and reports
  `F280037C` metadata. CMake separately verifies the C2000Ware
  `TMS320F280039C.ccxml` target configuration; the generic selector is also
  used by C2000Ware's F280039C `empty_sysconfig_100pz` project. Generated files
  are not compiled or linked, and no pin configuration is generated by this
  project. A separate debug-session and hardware review remain required before
  target configuration or flashing. A direct `TMS320F280039C` SysConfig part
  selection is rejected by this SysConfig version, so exact SysConfig device
  selection remains a pre-flash blocker.
- No ePWM, ADC trigger, pin mux, gate enable, DRV8353 SPI transfer, CAN,
  RS485, SCIA, eQEP, Hall, FOC, calibration, persistent storage, or wire
  protocol is implemented.
- A 3.3 V read-only `dbgjtag` JTAG IR/DR integrity scan is recorded in the
  [low-voltage preflight](hmc48200t-rev-a-low-voltage-jtag-preflight-2026-08-01.md).
  It did not reset the target or access memory, and it proves only chain
  integrity. No controlled target reset, firmware or Flash load, clock
  measurement, peripheral transfer, protection timing, current measurement,
  encoder feedback, or motor operation was performed.
- The planned controlled bring-up sequence and blank execution record are
  documented in [the first-board test plan](hmc48200t-rev-a-first-board-test-plan.md)
  and [record template](hmc48200t-rev-a-first-board-test-record-template.md).
  They are not evidence that any test has been performed.
- C2000Ware `26.01.00.00` must not be mixed with the external UMCL `5.04.00.00`
  reference profile in a target build.
