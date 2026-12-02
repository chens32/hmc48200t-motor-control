# Fault Handling Standard

Fault behavior must be deterministic and documented.

## Fault Classes

- Hardware trip
- Over-current
- Over-voltage
- Under-voltage
- Over-temperature
- Sensor invalid
- Communication loss
- Parameter invalid
- Watchdog or control-loop timing fault

## Rules

- Fault latching behavior must be documented.
- Fault polarity must be documented at the interface and board level.
- Fault clearing must define required conditions.
- Firmware must not mask hardware trip signals.
- Logs must preserve enough context to debug the first fault.
- Changing fault behavior requires verification update.

