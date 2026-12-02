# HMC48200T Rev A Main MCP Source Audit

## Scope

This is a read-only design-evidence audit for the output-disabled HMC48200T
Rev A firmware binding. It records a live JLCEDA `Main` snapshot and
cross-checks the board mapping against the dated ODB++, BOM, and pick-and-place
exports. It does not configure a peripheral, change the schematic, flash a
target, or establish hardware functionality.

## Method

On 2026-07-16, the local `jlc-eda-ws-mcp` wrapper connected to the JLCEDA
bridge on `ws://127.0.0.1:9050/`. The extension reported JLCEDA Professional
`3.2.149.88089769` and project UUID `76985b5c0bf6405bae4d74debefdcdeb`.

The audit used only read-oriented MCP operations:

- `jlc_status` to confirm the bridge connection;
- `jlc_eda_invoke` with `dmt_Schematic.getAllSchematicPagesInfo` and
  `dmt_EditorControl.openDocument` to enumerate and open each Main page;
- `jlc_document_get_source` to obtain complete per-page source text;
- `jlc_schematic_find_by_designator` and `jlc_schematic_get_component_pins`
  for U301, U302, U303, U304, and U401; and
- source-label parsing for the board-binding net names.

No write, save, DRC, or placement tool was called.

## Design Snapshot

The Main schematic UUID is `6de53c6792ad41aa`. The following source
fingerprints are SHA-256 of the UTF-8 text returned by
`jlc_document_get_source`; they make the reviewed design state reproducible
without committing the EDA source export.

| Page | Page UUID | Source characters | SHA-256 |
| --- | --- | ---: | --- |
| `01_PreCharge` | `2e159321b318c591` | 259326 | `e234f3bbb38d0c63cb0aea29574dc6c881fb5291730be3fa1940be2f58c6c345` |
| `02_Power` | `952051fbff23f871` | 188192 | `11aa91f4cc95388385ba1cc0b70b079fb072a8acb8f329619486585cb27171cb` |
| `03_Control` | `3fce6d961a68f353` | 745901 | `60ce02aa44004ec40afdf11893d80e75a19b678e09bddedbc1d2c92e8228b69a` |
| `04_Driver` | `f31e6a7803d00e68` | 750482 | `f0979a572d4f0dd2807e9ecdb1a264e1b0b76eaf8bc60d231fdf590765b825ca` |
| `05_EXTIO` | `e9b092bdba1a5d29` | 109628 | `74940427b64821e02b200a7c7769aad152fe106059e6908be3a7c1aa2215b2ab` |

## Component and Net Evidence

`03_Control` contains U301 with the expected 100-pin C2000 symbol signature,
U302 and U303 with the 8-pin CAN transceiver signature, and U304 with the
8-pin RS485 transceiver signature. `04_Driver` contains U401 with the 41-pin
DRV8353 symbol signature. The ODB++ and BOM remain the part-value and
package-pad evidence for these references.

| Binding area | Main source evidence | ODB++ package-pad cross-check |
| --- | --- | --- |
| CAN | `CAN_TX`, `CAN_RX`, and `CAN_STB` labels occur on separate U301-side and U302 pin-side wire segments | U301 pads 50/51/52 to U302 pads 1/4/8 |
| CAN-FD | `FDCAN_TX`, `FDCAN_RX`, and `FDCAN_STB` labels occur on separate U301-side and U303 pin-side wire segments | U301 pads 48/49/53 to U303 pads 1/4/8 |
| RS485 | `SCIB_TX_RS485`, `SCIB_RX_RS485`, and `RS485_DE` labels occur on separate U301-side and U304 pin-side wire segments | U301 pads 65/66/67 to U304 pads 4/1/2+3 |
| DRV control | `GDRV_FAULT`, `GDRV_EN`, `GDRV_SPI_CS`, `GDRV_SPI_MISO`, and `GDRV_SPI_MOSI` labels occur in Control and Driver source; U401 pin names match nFAULT, ENABLE, nSCS, SDO, and SDI | U301 pads 80/82/95/97/98 to U401 pads 26/31/30/27/28 |
| Sampling | `ISNS_U_OUT`, `ISNS_V_OUT`, and `ISNS_W_OUT` labels occur in Control and Driver source; U401 pin names match SOA, SOB, and SOC | U301 pads 19/20/21 to U401 pads 23/22/21 |
| Bus and temperature | `VBUS_SNS_OUT`, `VSNS_DCLINK`, `TEMP_NTC0`, and `TEMP_NTC1` labels occur in Control source | U301 pads 17/18/14/15 |

## Result and Limits

The audit supports the existing data-only mapping as
`design_derived_unverified`; it does not upgrade any signal to firmware
support. Output control remains unavailable.

- `PWM1P` through `PWM3N` were found at the U401 side only. No MCU ePWM mux,
  polarity, timing, trip, or gate action is established.
- `GDRV_SPI_CLK` labels exist in the Control and Driver pages, but the
  MCU-side tie and pin mux remain unresolved. The dated ODB++ cross-check
  confirms U401 pad 29 on that net, while U301 pads 6 and 7 are
  `MCU_GPIO47` and `MCU_GPIO48`; neither is inferred as a clock source.
- eQEP/Hall connector option, pulls, polarity, and mode selection remain
  unresolved.
- `jlc_schematic_verify_netlist` timed out after 30 seconds for both Control
  and Driver. It was not counted as a pass.
- The source-wire fallback reports pin-to-wire coordinate-offset misses for
  some symbol pins. It was used to locate named labels, not as endpoint-level
  electrical proof.
- No board, probe, flash, ADC, PWM, gate-enable, communication, calibration,
  protection, motor, or thermal test was performed.

Any change to the Main schematic invalidates these fingerprints and requires a
new audit before the binding is used for hardware configuration.
