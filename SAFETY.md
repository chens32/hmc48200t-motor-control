# Hardware and firmware safety

The portable SDK and pre-silicon board binding are not a certified motor-control product. The binding is deliberately configuration-blocked pending direct pin-by-pin hardware review. It must not be flashed or used to energize a power stage merely because it compiles.

Before any separately authorized live experiment: establish the actual board revision and connections, use a 24 V current-limited bench supply appropriate to the configured undervoltage threshold, keep PWM and gate-drive enable disabled, and verify supplies, precharge, sampled values, fault inputs, and the disabled state. Stop if a required board, debugger, instrument, or fresh measurement is unavailable. Never reuse an old COM port, scope address, or report as proof of current readiness.

Hardware design targets of 50 A bus current and 200 A peak phase current are not validated ratings. Thermal limits, regeneration, precharge MOSFET SOA, repeated automatic retry, and stored bus-capacitor energy require their own review. Software shutdown and upstream current limiting do not eliminate downstream capacitor-discharge faults.

No CI job or repository-maintenance script may flash, clear target faults, arm, enable PWM, or run a motor. Safety-related changes require human review with identified hardware and retained test evidence.
