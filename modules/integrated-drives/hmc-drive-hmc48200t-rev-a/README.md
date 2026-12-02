# hmc-drive-hmc48200t-rev-a

`hmc-drive-hmc48200t-rev-a` is the concept-only module record for the
HMC48200T Rev A single-board integrated drive represented by the JLCEDA `Main`
design. It records an output-disabled pre-silicon firmware foundation without
claiming that a physical board, connector, protection chain, current rating, or
motor-control function has been verified.

## Current Status

```text
status: concept
verification: unverified
firmware output control: unavailable
```

The canonical design source is JLCEDA `Main`. The dated ODB++, BOM, and
pick-and-place exports are cross-checks only. See the
[Main MCP audit](../../../verification/hmc48200t-rev-a-main-mcp-audit.md) and
[pre-silicon verification record](../../../verification/hmc48200t-rev-a-pre-silicon.md).

## Recorded Boundary

- The MCU is source-derived as `TMS320F280039C`; the gate driver is
  source-derived as `DRV8353SRTAT`.
- The board binding is data-only. It configures no GPIO, PWM, ADC, SPI, CAN,
  RS485, SCIA, eQEP, Hall, JTAG, or power output.
- The draft I/O contract is
  [`hmc-if-hmc48200t-rev-a-pre-silicon-v2`](../../../interfaces/hmc-if-hmc48200t-rev-a-pre-silicon-v2.yaml).
  It grants no physical connector or peripheral configuration permission;
  every signal is configuration-blocked until direct Main and connector proof
  establishes its endpoint, polarity, power-on default, and voltage domain.
- PWM paths, DRV SPI clock, eQEP/Hall semantics, JTAG/P301 details, and the
  external connector set remain blocked pending direct source evidence.

## No Capability Claims

This module does not claim a bus-voltage range, continuous or peak current,
thermal performance, hardware protection timing, firmware support, kit
compatibility, release approval, or motor operation. Those require the
controlled first-board plan and subsequent evidence.

See `hardware/`, `firmware/`, `verification/`, and `manufacturing/` for the
separate evidence boundaries.
