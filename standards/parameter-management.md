# Parameter Management Standard

Parameters must not be scattered through code and documents.

## Parameter Classes

- `board`: fixed by hardware design or board revision.
- `motor`: target motor model or measured motor data.
- `kit`: validated combination limits.
- `runtime`: user-adjustable operating settings.
- `production_calibration`: unit-level factory data.

## Rules

- Parameters must include units.
- Safety limits must have min/max constraints.
- Runtime parameters must have safe defaults.
- Parameter migration must be documented when format changes.

