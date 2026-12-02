# Module Lifecycle Standard

## Status Values

```text
concept
evt
dvt
pvt
mp
deprecated
eol
```

## Module Types

```text
control_board
power_board
integrated_drive
peripheral
```

`integrated_drive` is a single-board motor-control module that combines MCU/control, power stage, sensing, protection, and external interfaces on one PCB.

## Meaning

- `concept`: requirements and early design only.
- `evt`: engineering validation in progress or complete.
- `dvt`: design validation in progress or complete.
- `pvt`: production validation in progress or complete.
- `mp`: approved for mass production.
- `deprecated`: supported but not recommended for new designs.
- `eol`: no longer supported except where explicitly stated.

## Rules

- Status must be present in every `module.yaml` and `kit.yaml`.
- Status cannot advance without evidence.
- `mp` requires manufacturing, traceability, release, and verification records.
- `deprecated` and `eol` require replacement guidance.
