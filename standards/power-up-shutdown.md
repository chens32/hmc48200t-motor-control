# Power-Up and Shutdown Standard

Power sequencing must be explicit.

## Power-Up Rules

- Start in output-disabled state.
- Validate configuration before enabling PWM.
- Validate ADC offsets before closed-loop control.
- Validate fault input state before gate drive enable.
- Use current and voltage limits during bring-up.

## Shutdown Rules

- Disable PWM deterministically.
- Put gate driver into documented safe state.
- Record shutdown reason where possible.
- Preserve fault state until reviewed or explicitly cleared.

## Rules

- Startup and shutdown behavior belongs in kit or board documentation.
- Changes require safety review when power output behavior changes.

