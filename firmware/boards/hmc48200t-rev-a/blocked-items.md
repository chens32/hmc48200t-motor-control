# Blocked HMC48200T Rev A Items

These items are deliberately absent from usable configuration:

- Every entry in the HMC48200T Rev A pre-silicon map: package-pad and net-label
  observations remain distinct from usable electrical bindings. Until a direct
  pin-by-pin Main and connector review proves endpoint, polarity, power-on
  default, voltage domain, and connector semantics, every configuration status
  is `BLOCKED` and every MCU-driven output reset default is `UNCONFIRMED`.
- `PWM1P`, `PWM1N`, `PWM2P`, `PWM2N`, `PWM3P`, and `PWM3N`: the ODB++ export
  shows the DRV8353 inputs, but the MCU-side path crosses unnamed nets. No
  ePWM mux, polarity, deadtime, trip, or gate action is defined. The 2026-07-16
  Main MCP source audit confirmed the U401-side labels only; it did not
  establish an MCU-side PWM path.
- `GDRV_SPI_CLK`: ODB++ confirms this net at U401 pad 29, but no U301 pad
  carries the same named net. In particular, U301 pads 6 and 7 are
  `MCU_GPIO47` and `MCU_GPIO48`, not the driver clock. The 2026-07-16 Main MCP
  source audit confirms the control- and driver-page clock labels, but it does
  not resolve an MCU-side tie or select a pin mux.
- eQEP/Hall A/B/C/index: nets share semantic labels. Connector population,
  pull state, polarity, and whether eQEP or Hall is selected are not inferred.
- ADC channel mux, scaling, offset, timing, trigger, and calibration:
  named analog nets are recorded only; no converter is configured.
- CAN, CAN-FD, RS485, and SCIA message framing, baud rate, interrupts, and
  external connector behavior: no protocol or live peripheral behavior exists.
- JTAG/P301: the 2026-07-15 ODB++ cross-check identifies a 14-pad IDC footprint
  and the TMS/TDI/TDO/TCK paths to U301 pads 62/63/61/60. The canonical Main
  audit did not capture the P301 endpoint inventory, so header orientation,
  reference/reset nets, voltage domain, and probe compatibility are blocked.
  This does not authorize target configuration, flashing, or debug use.
- External connector family, mating part, physical pinout, keying, numeric
  voltage level, and requiredness: the draft interface contract records these
  as unresolved and grants no physical configuration permission.
- Flash, programming, persistent parameters, FOC, and motor operation: deferred
  until a physical board is connected and reviewed.
