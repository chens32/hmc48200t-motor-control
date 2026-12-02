# Firmware Boundary

The module uses the project-owned `ti-c2000-f28003x` compile-only platform,
the `hmc48200t-rev-a` data-only board binding, and the
`hmc48200t-pre-silicon-smoke` application. Their only permitted runtime path is
logical `BOOT`, `SELF_TEST`, and `READY` with output control unavailable.

No GPIO, ePWM, ADC, SPI transfer, CAN, RS485, SCIA, eQEP, Hall, JTAG, Flash,
FOC, persistent storage, communication protocol, or physical power-output
behavior is implemented for this module.
