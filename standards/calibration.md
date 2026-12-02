# Calibration Standard

Calibration data must be explicit, traceable, and scoped.

## Calibration Types

- Current sense gain and offset.
- Bus voltage scale.
- Phase voltage scale.
- Temperature sensor curve.
- Dead time.
- Protection threshold mapping.
- Encoder or position sensor alignment.

## Rules

- Calibration must specify scope: board, motor, kit, runtime, or production unit.
- Production calibration must be traceable to unit or batch.
- Calibration-affecting BOM changes require review.
- Invalid calibration data must prevent unsafe operation.

