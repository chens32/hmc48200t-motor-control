# Firmware Layering Standard

Firmware must separate reusable control logic from hardware-bound configuration.

## Layers

```text
firmware/common/      reusable control logic
firmware/platforms/   MCU, SDK, HAL, generated platform configuration
firmware/boards/      board-specific PWM, ADC, GPIO, protection, calibration
firmware/apps/        kit-level application profiles
```

## Reusable

- FOC algorithms.
- State machines.
- Communication protocol logic.
- Diagnostics.
- Parameter management.
- Logging.

## Hardware-Bound

- PWM channel mapping.
- ADC channel mapping.
- Sampling timing.
- Comparator and Trip configuration.
- Protection thresholds.
- Fault polarity.
- Calibration defaults.
- Startup and shutdown behavior.

## Rules

- `firmware/common/` must not directly reference concrete GPIO, ADC, PWM, or board revision IDs.
- Board-specific values must be concentrated in board or kit configuration.
- Changing board bindings requires naming affected hardware revisions in the PR.
- Integrated drives still use board-specific bindings. Their internal control-to-power-stage connections are hardware-bound configuration, not reusable common logic.
- Vendor reference labs and examples may be studied outside the repository, but their source, generated configuration, and board mappings must not be copied into any firmware layer.
- A vendor SDK source import requires a human-approved ADR, license review, source provenance record, and an explicit compatibility review before implementation.
