# Integrated Drives

Integrated drives are single-board motor-control modules that combine MCU/control, gate drive, power stage, sensing, protection, and external interfaces on one PCB.

Use this module type when the design is intentionally not split into separate control-board and power-board modules.

## Rules

- Module type is `integrated_drive`.
- Module IDs use the `hmc-drive-*` prefix.
- The internal MCU-to-power-stage boundary is implementation detail, not a board-to-board interface contract.
- External interfaces still require versioned interface IDs, for example DC input, motor phase output, Hall, ABZ encoder, CAN, UART debug, or brake.
- Continuous phase-current capability must be specified as RMS and tied to thermal assumptions.
- DC bus current limits must be specified separately from phase-current capability.

## Required Files

Every integrated drive directory must include:

```text
README.md
module.yaml
CHANGELOG.md
hardware/
firmware/
verification/
manufacturing/
```
