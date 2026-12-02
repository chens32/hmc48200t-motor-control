# HMC48200T Rev A Board Binding

This is a design-derived, unverified, pre-silicon binding for the HMC48200T
integrated drive board. It is intentionally data-only: it does not configure
GPIO, ADC, SPI, CAN, RS485, eQEP, Hall, PWM, or the DRV8353.

The canonical source is the JLCEDA `Main` schematic. A read-only MCP source
audit was completed on 2026-07-16 against the live project. It enumerated the
five Main pages, read each page source, and checked the relevant component
pin signatures and named-net labels. The dated ODB++ and BOM retain the
package-pad cross-check. This is not an end-to-end exported netlist or
hardware validation, so the map remains `design_derived_unverified`. The
mapping never grants output control:

- `hmc_hmc48200t_rev_a_output_control_available()` always returns `false`;
- the converted enable prechecks set `output_control_available` to `false`;
- a nominal input snapshot reports `configuration_invalid`, rather than an
  informational safe state, while output configuration remains unavailable;
- PWM mappings are blocked because the MCU-side paths are unnamed in the ODB++
  export; and
- eQEP/Hall signals are blocked until a pin-by-pin connector review confirms
  the selected semantics and polarity.

The draft interface ID is
`hmc-if-hmc48200t-rev-a-pre-silicon-v2`. It records source-derived
package-pad/net-label evidence separately from configuration permission.
Every signal remains `BLOCKED`; every MCU-driven output power-on default is
`UNCONFIRMED`; and the current failure action is `no_configuration`. It does
not establish a numeric voltage level, connector pinout, GPIO setting, or
hardware peripheral configuration.

See [design-evidence.md](design-evidence.md) and the
[Main MCP audit](../../../verification/hmc48200t-rev-a-main-mcp-audit.md) for
the evidence boundary, and [blocked-items.md](blocked-items.md) for the
explicit non-implementation list.
