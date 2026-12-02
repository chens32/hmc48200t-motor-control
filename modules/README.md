# Modules

Modules are reusable product units.

## Module Types

- `control_board`
- `power_board`
- `integrated_drive`
- `peripheral`

## Required Files

Every module directory must include:

```text
README.md
module.yaml
CHANGELOG.md
hardware/
firmware/
verification/
manufacturing/
```

Use `templates/module.yaml` when adding a module.

Use `templates/integrated-drive-module.yaml` for a single-board drive that combines MCU/control, power stage, sensing, protection, and external motor-control interfaces on one PCB.
