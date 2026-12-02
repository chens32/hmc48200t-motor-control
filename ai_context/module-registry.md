# Module Registry

Register every control board, power board, integrated drive, and peripheral module here when it is added to `modules/`.

| Module ID | Type | Rev | Status | Interface | Notes |
|---|---|---|---|---|---|
| hmc-drive-48v-40a-beta-rev-a | integrated_drive | A | concept | TBD | Universal 48 V beta integrated drive; sensor feedback interface planned |
| hmc-drive-hmc48200t-rev-a | integrated_drive | A | concept | hmc-if-hmc48200t-rev-a-pre-silicon-v2 | Design-derived evidence only; every signal configuration-blocked and output-disabled |

## Rules

- Every module directory must have a matching row.
- Every module must have `module.yaml`.
- Status must follow `standards/module-lifecycle.md`.
- Interface IDs must exist under `interfaces/`.
