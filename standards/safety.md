# Safety Standard

Motor-control hardware can create high current, high voltage, heat, and uncontrolled motion. Safety rules are mandatory.

## Hard Rules

- Power output must not enable automatically at power-up.
- PWM enable must require prechecks.
- Hardware protection has priority over firmware protection.
- Fault clearing must require explicit conditions.
- Invalid parameters must force a safe state.
- Protection behavior changes require retest.
- Unknown hardware revision must not be operated as a known revision.

## Required Prechecks Before PWM Enable

- Valid board identity or configuration.
- Valid bus voltage range.
- Valid current sense calibration.
- Valid temperature reading where applicable.
- No active hardware fault.
- Safe command source state.
- Explicit enable command.

## Evidence

Safety-related PRs must include test evidence or clearly state why the change is documentation-only.

