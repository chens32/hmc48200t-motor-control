# Interfaces

Interfaces define contracts between modules.

## Rules

- Every interface has a versioned ID such as `hmc-if-power-v1`.
- Interface files must document pinout, signal direction, voltage, polarity, optionality, and safety semantics.
- Interface changes follow `standards/interface-versioning.md`.
- Modules reference interface IDs from `module.yaml`.

Use `templates/interface.yaml` when adding an interface.

## Draft HMC48200T Contract

`hmc-if-hmc48200t-rev-a-pre-silicon-v2` records the HMC48200T Rev A
signal-by-signal evidence boundary without claiming an external connector
pinout or hardware-configurable interface. It separates design-derived
package-pad/net-label evidence from configuration permission: every signal is
currently `blocked`, and every unproven MCU-driven power-on default is
`unconfirmed`. It is referenced by the concept-only
`hmc-drive-hmc48200t-rev-a` module record and remains draft/unverified until a
direct source-design and connector review can establish a later contract.
