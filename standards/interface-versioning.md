# Interface Versioning Standard

Interfaces are contracts between modules. They must not be changed silently.

## Major Version Change Required

- Pinout changes.
- Signal polarity changes.
- Voltage or current range changes.
- Required signal becomes optional, or optional signal becomes required.
- Protection, fault, enable, or shutdown semantics change.
- Timing requirement changes that affect firmware or hardware compatibility.
- Connector mechanical keying changes.

## Minor-Compatible Change

- Add optional signal with no effect on existing modules.
- Add documentation clarifying existing behavior.
- Add non-breaking test requirement.

## Rules

- Interface files live in `interfaces/`.
- Interface IDs are referenced from `module.yaml` and `kit.yaml`.
- Changing an interface requires reviewing affected modules and kits.
- PRs that change interfaces require hardware and firmware review.
- Integrated drives do not require a `control_to_power_board` interface for their internal PCB connections. Their external power, motor, sensor, communication, and brake connections still require versioned interface IDs.
