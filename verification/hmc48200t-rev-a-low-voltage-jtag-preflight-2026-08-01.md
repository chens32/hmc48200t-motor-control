# HMC48200T Rev A Low-Voltage JTAG Preflight Record

## Status and Scope

Status: observed, out-of-sequence, and non-gating. Date: 2026-08-01.

This report preserves a deliberately limited JTAG chain preflight performed
with the target board powered at 3.3 V only. It is not a pass of any step in
the controlled [first-board test plan](hmc48200t-rev-a-first-board-test-plan.md).
In particular, Steps 1 through 4 were not recorded, P301 remains blocked by
the direct-source evidence gate, and no target identification, reset, clock,
firmware, peripheral, or power-stage result is claimed.

The pre-silicon baseline remains `8b438625ba8e5f542e8b3387aac5f579029c6fdd`.
No image from that baseline was loaded or flashed during this preflight.

## Recorded Conditions

| Field | Recorded value |
| --- | --- |
| Record ID | `hmc48200t-rev-a-low-voltage-jtag-preflight-2026-08-01` |
| Test target | Assembled HMC48200T candidate board; revision, serial, assembly record, and fitted-BOM verification were not recorded. |
| Power condition | Operator stated that only 3.3 V was applied; the high-voltage bus was not powered. |
| Motor and external-load condition | Not recorded; this test did not configure or drive any output. |
| Probe | TI XDS110; probe serial and calibration status were not recorded. |
| Recovery before scan | Operator removed and restored 3.3 V before this scan. |
| Firmware or Flash operation | None. No firmware was loaded, no Flash was programmed, and no target program was run. |
| Debugger path | `dbgjtag.exe` only. DSS was not used for this recorded scan. |

## Supplemental Boot-Strap Observation

After the recorded integrity scan, the operator reported `BOOT24=1` and
`BOOT32=1`. No probe point, instrument, timestamp, reset-sampling evidence,
OTP configuration, emulation override, or Flash-content record was captured,
so this is an operator observation rather than a pass criterion for the scan.

For the factory F280039C BootROM mapping, BMSP1 is GPIO24 and BMSP0 is GPIO32.
The value `BOOT24=1`, `BOOT32=1` therefore decodes as `0b11`, which is
`FLASH_BOOT` from Bank 0 Sector 0. This selection can execute an existing
Flash image after reset; it is not an output-disabled or no-run state. It does
not establish that the observed board used factory OTP boot configuration, had
no emulation override, or contained a safe Flash image.

This supplemental observation changes no status in this record and does not
authorize a reset, Debug Server attachment, RAM-image load, Flash operation,
or output configuration.

## Method and Safety Boundary

The operator explicitly authorized a read-only JTAG integrity scan. The exact
arguments and executable-relative path were:

```powershell
& '<TI_CCS_ROOT>\ccs\ccs_base\common\uscif\dbgjtag.exe' '-f' '@xds110' '-S' 'integrity'
```

The command exercises JTAG IR and DR scan patterns. It does not use the TI
Debug Server, execute a GEL script, load firmware, program Flash, read or
write MCU memory, reset the MCU, configure an MCU peripheral, or resume the
CPU.

An earlier, separate DSS connection attempt is excluded from this result. Its
default target configuration ran the F280039C GEL startup sequence despite
using `connect(false)`. The board was subsequently power-cycled before this
`dbgjtag` scan. That prior behavior must not be treated as a non-invasive
connection method and must not be repeated without a separately reviewed
procedure; the durable restriction is defined in the
[target debugger startup ADR](../ai_context/decisions/2026-08-01-hmc48200t-target-debugger-startup-boundary.md).

## Raw Debugger Transcript

The following stdout was captured from the authorized command. It is embedded
here because no external instrument-log location or immutable storage reference
was recorded during the session.

```text
-----[Perform the Integrity scan-test on the JTAG IR]------------------------

This test will use blocks of 64 32-bit words.
This test will be applied just once.

Do a test using 0xFFFFFFFF.
Scan tests: 1, skipped: 0, failed: 0
Do a test using 0x00000000.
Scan tests: 2, skipped: 0, failed: 0
Do a test using 0xFE03E0E2.
Scan tests: 3, skipped: 0, failed: 0
Do a test using 0x01FC1F1D.
Scan tests: 4, skipped: 0, failed: 0
Do a test using 0x5533CCAA.
Scan tests: 5, skipped: 0, failed: 0
Do a test using 0xAACC3355.
Scan tests: 6, skipped: 0, failed: 0
All of the values were scanned correctly.

The JTAG IR Integrity scan-test has succeeded.

-----[Perform the Integrity scan-test on the JTAG DR]------------------------

This test will use blocks of 64 32-bit words.
This test will be applied just once.

Do a test using 0xFFFFFFFF.
Scan tests: 1, skipped: 0, failed: 0
Do a test using 0x00000000.
Scan tests: 2, skipped: 0, failed: 0
Do a test using 0xFE03E0E2.
Scan tests: 3, skipped: 0, failed: 0
Do a test using 0x01FC1F1D.
Scan tests: 4, skipped: 0, failed: 0
Do a test using 0x5533CCAA.
Scan tests: 5, skipped: 0, failed: 0
Do a test using 0xAACC3355.
Scan tests: 6, skipped: 0, failed: 0
All of the values were scanned correctly.

The JTAG DR Integrity scan-test has succeeded.
```

## Result and Limits

| Check | Result | What it establishes | What it does not establish |
| --- | --- | --- | --- |
| JTAG IR integrity | Pass, 6/6 patterns | The observed JTAG instruction-register chain transferred the test patterns without failure. | Target identity, P301 orientation, reset behavior, clock, DCSM state, or firmware execution. |
| JTAG DR integrity | Pass, 6/6 patterns | The observed JTAG data-register chain transferred the test patterns without failure. | MCU memory access, Flash contents, GPIO state, output safety at pins, or any peripheral function. |

This result does not authorize DSS attachment, GEL execution, Flashing, RAM
image loading, SPI access, ADC use, PWM, `GDRV_EN`, motor connection, bus
power, or current testing. It does not change the HMC48200T module from
`concept`, and it does not create a hardware-support or release claim.

## Required Follow-Up

1. Complete the recorded assembly and unpowered-continuity steps before any
   controlled source power is applied.
2. Obtain direct `Main`/P301 endpoint evidence before treating any JTAG header
   relationship as approved for target-debug operations.
3. Record board identity, source limits, probe serial number, operator, and
   raw evidence location for every later controlled step.
4. Use a separately reviewed no-GEL target-access procedure before any MCU
   debug-session operation. A normal DSS target connection is not covered by
   this preflight.
