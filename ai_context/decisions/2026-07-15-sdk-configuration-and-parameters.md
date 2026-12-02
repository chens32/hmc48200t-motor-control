# ADR: SDK Configuration and Parameter Model

## Status

Accepted for SDK v0.

## Context

The project standards distinguish board, motor, kit, runtime, and production
calibration parameters. No common representation or validation behavior was
defined, which risks putting safety limits and calibration values into unrelated
source files.

## Decision

- Parameter classes are `board`, `motor`, `kit`, `runtime`, and
  `production_calibration`.
- A common parameter definition contains a stable numeric ID, class, explicit
  unit, value, minimum, maximum, and safety-critical marker.
- A parameter set declares its source as a board binding, motor profile, kit
  profile, runtime command, or production calibration. An unspecified source
  is invalid.
- Common code validates parameter format version, source, integrity result,
  unit/class identifiers, ranges, and duplicate IDs. Invalid parameters must
  block a transition to an output-enabled state.
- Persistent storage, transport encoding, and CRC calculation are platform or
  application responsibilities. The common layer receives an explicit
  `integrity_valid` result rather than assuming a storage format.
- Board constants and calibration defaults belong in a board binding. Motor and
  kit values belong to their respective configuration records. Runtime values
  must be bounded by the board and kit limits.
- A serialized on-flash format is intentionally deferred until the first
  platform storage implementation and migration requirements are known.

## Alternatives Considered

- Use unbounded global variables for all settings. Rejected because limits,
  units, provenance, and validation would be implicit.
- Define a binary flash format before a storage backend exists. Rejected because
  it would prematurely bind all future platforms to an unvalidated format.
- Store board and motor values in the common control algorithm. Rejected because
  this mixes reusable logic with hardware and kit configuration.

## Consequences

- The common layer provides semantic validation now, while storage format and
  production calibration remain explicitly unimplemented.
- Future parameter serialization requires a versioned design decision and
  migration behavior before it can be released.
- Board-specific protection thresholds are not introduced by this ADR.

## Affected Areas

- `firmware/common/`
- `firmware/boards/`
- `firmware/apps/`
- future parameter-storage implementations
