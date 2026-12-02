# Common Firmware Layer

This directory contains portable C99 SDK code. It does not own GPIO, PWM, ADC,
SPI, MCU registers, board IDs, electrical scaling, protection thresholds, or
calibration defaults.

The initial foundation provides:

- result and fault types;
- a safe-state control state machine;
- semantic parameter validation with an explicit source classification; and
- a small platform operations contract.

Board and platform layers must turn the state machine's permission result into
hardware action. A common-layer transition never enables a physical output.
The fault manager preserves both the first and latest latched fault record.
Fault codes also expose stable lowercase strings so a board binding can create
data-only diagnostic events without configuring a physical logging interface.
