# Firmware Boards

Board bindings own hardware revision-specific pin maps, ADC scaling and
sampling, PWM timing, trip routing, fault polarity, protection defaults, and
calibration defaults.

`hmc48200t-rev-a` is a data-only, design-derived-unverified binding. It
preserves source evidence and explicitly blocked nets, but does not configure
a physical peripheral or grant power-output permission.
