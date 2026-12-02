# HMC48200T Rev A Design Evidence

## Evidence Boundary

| Item | Status |
| --- | --- |
| Canonical mapping source | JLCEDA `Main` schematic, Rev A |
| Direct `Main` read in this implementation | Read-only MCP source audit completed 2026-07-16 in JLCEDA Professional v3.2.149; see [audit](../../../verification/hmc48200t-rev-a-main-mcp-audit.md) |
| Cross-check source | `odb++_pcb_2026-07-15.tgz`, SHA-256 `FB280EB3E7B68133E3E2A035300CF874260BC3C1CA0D5896A63CAF585A2CF7DE` |
| BOM cross-check | `BOM_Board1_main_2026-07-15.xlsx`, SHA-256 `2A4B88F423D77F13CE97A54524E9AF594F52DD70E6D296965CB736F26F4DFE43` |
| Pick-and-place cross-check | `PickAndPlace_main_2026_07_15.xlsx`, SHA-256 `698174390418947722D446DB004D26B0D363A25D003B8A2C81E4DC04879846CA` |

The MCP audit read all five pages of `Main`: `01_PreCharge`, `02_Power`,
`03_Control`, `04_Driver`, and `05_EXTIO`. On `03_Control`, it directly read
U301's 100-pin symbol signature and the U302/U303 CAN and U304 RS485 pin
signatures, together with the named communication-net label segments. On
`04_Driver`, it directly read U401's 41-pin driver signature and the named
SPI, FAULT, enable, PWM, and current-sense label segments. The dated ODB++
and BOM records provide the part-value and package-pad cross-check.

The C source records the package-pad and net relationships used by the
data-only binding. The MCP source audit does not prove every MCU endpoint,
connector option, polarity, power-on default, electrical level, or hardware
behavior. The JLCEDA netlist verifier timed out for the control and driver
pages, so no mapping is promoted on the basis of a complete netlist.

The active v2 contract separates this limited source evidence from permission
to configure a signal. A row can retain
`design_derived_unverified` package-pad/net-label evidence while its
configuration status remains `BLOCKED`. Every MCU-driven output power-on
default is `UNCONFIRMED`; no proposed GPIO level is treated as an established
electrical reset state.

## Covered Functional Nets

| Function | MCU-side evidence | Driver or transceiver cross-check |
| --- | --- | --- |
| DRV8353 FAULT / EN | U301 pads 80 / 82 in ODB++; corresponding labels in Control source | U401 pads 26 / 31 and corresponding Driver-source labels |
| DRV8353 SPI CS / MISO / MOSI | U301 pads 95 / 97 / 98 in ODB++; corresponding labels in Control source | U401 pads 30 / 27 / 28 and corresponding Driver-source labels |
| DRV8353 SPI clock | no U301 pad has `GDRV_SPI_CLK`; U301 pads 6 / 7 are `MCU_GPIO47` / `MCU_GPIO48` | U401 pad 29 is `GDRV_SPI_CLK`; blocked pending endpoint proof |
| Three phase current sense | U301 pads 19 / 20 / 21 in ODB++; corresponding labels in Control source | U401 pads 23 / 22 / 21 and corresponding Driver-source labels |
| Bus / DC-link / temperature sense | U301 pads 17 / 18 / 14 / 15 in ODB++ | `VBUS_SNS_OUT`, `VSNS_DCLINK`, `TEMP_NTC0`, and `TEMP_NTC1` labels in Control source |
| CAN / CAN-FD | U301 pads 50/51/52 and 48/49/53 in ODB++; U301-side source labels | Matching labels at U302 and U303 pin-side segments in Control source |
| RS485 | U301 pads 65/66/67 in ODB++; U301-side source labels | Matching `SCIB_TX_RS485`, `SCIB_RX_RS485`, and `RS485_DE` labels at U304 pin-side segments |
| SCIA | U301 pads 100 / 1 | MCU named nets; external connector confirmation pending |
| JTAG / P301 | The 2026-07-16 Main audit did not record a P301 endpoint inventory | 2026-07-15 ODB++ cross-check: P301 is a 14-pad IDC footprint; `JTAG_TMS`/`TDI`/`TDO`/`TCK` connect to P301 pads 1/3/7/11 and U301 pads 62/63/61/60 |
| eQEP / Hall | U301 pads 9 / 10 / 11 / 12 in ODB++ | shared semantic names; blocked pending pin-by-pin connector review |
| PWM | no named direct U301-to-U401 path | U401 pads 32 through 37 have source labels; MCU path remains blocked |

No entry in this document approves a peripheral configuration or physical
output. Any design revision requires a new Main review before the binding can
move beyond `design_derived_unverified`/`blocked` status.

## Explicitly Blocked Connector Evidence

`P301` is recorded as a `BLOCKED` debug endpoint in the board binding. The
dated ODB++ export can reproduce its four JTAG pad-to-net paths, but it does
not replace a direct canonical `Main` review of header orientation, reference
voltage, reset/RTCK-related nets, voltage domain, or probe compatibility. No
firmware configuration, target session, or flashing permission follows from
this cross-check.

The `05_EXTIO` Main page was included in the source snapshot, but the original
audit did not produce a complete external-connector inventory. Connector family,
mating part, pinout, keying, electrical levels, and requiredness remain
`BLOCKED` in the versioned interface contract.

The corresponding signal-by-signal evidence table and draft logical contract
is [`hmc-if-hmc48200t-rev-a-pre-silicon-v2`](../../../interfaces/hmc-if-hmc48200t-rev-a-pre-silicon-v2.yaml).
It records source reference, direction, MCU package-pad evidence, polarity,
power-on-default status, voltage-domain class, and safe failure action without
inferring a connector pinout or numeric voltage level. Every current record
has `configuration_status: blocked`.
