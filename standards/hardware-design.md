# Hardware Design Standard

Hardware designs must make current paths, sensing paths, protection paths, and serviceability reviewable.

## Required Review Areas

- Power path
- Gate-drive loop
- Current sensing
- Voltage sensing
- Protection chain
- Control ground, power ground, and sensing ground strategy
- Isolation and creepage where applicable
- Thermal path
- Connector rating and keying
- Test points

## Rules

- Power and sensing layout assumptions must be documented.
- Protection circuits must be reviewed separately from normal control paths.
- Hardware files must identify tool and version.
- Generated artifacts must not be treated as source of truth.
- Integrated drives must document the internal control, gate-drive, sensing, protection, and power-stage boundaries even though no board-to-board control-power interface exists.
