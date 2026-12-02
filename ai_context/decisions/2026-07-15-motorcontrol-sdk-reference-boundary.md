# ADR: MotorControl SDK Reference Boundary

## Status

Accepted for SDK v0.

## Context

The planned F28003x platform can benefit from the C2000Ware MotorControl SDK
and its Universal Motor Control Lab (UMCL) reference projects. The repository
also aims to keep reusable control logic independent of a single MCU vendor and
must not inherit EVM-specific pin maps, timing, or protection behavior.

The installed UMCL 5.04 reference profile includes C2000Ware 5.04 and requests
C2000 CGT 22.6.0.LTS. The project platform baseline separately records
C2000Ware 26.01 and C2000 CGT 25.11.1.LTS. Compatibility between these profiles
has not been established.

## Decision

- UMCL is external reference material only. It is not a repository dependency,
  submodule, vendored source tree, generated configuration source, or linked
  library.
- Repository code must be independently authored. UMCL source, example
  projects, EVM board files, SysConfig files, generated output, and compiled
  libraries must not be copied or modified in this repository.
- The project platform baseline and the UMCL reference profile are separate.
  A target build selects one profile and must not mix their C2000Ware,
  compiler, generated configuration, or library artifacts.
- Any implementation informed by UMCL must record the SDK version, logical
  reference location, behavior studied, and project-owned test evidence. It
  must not store local installation paths or copied source.
- The common firmware layer remains independent of C2000Ware and the
  MotorControl SDK. A future direct vendor SDK import requires a new
  human-approved ADR, license review, provenance record, and compatibility
  evidence.

## Alternatives Considered

- Fork and modify Universal Motor Control Lab. Rejected because it couples the
  product to EVM configuration, obscures project ownership, and conflicts with
  the portable SDK boundary.
- Link selected MotorControl SDK libraries immediately. Rejected because the
  required toolchain pairing and portability impact have not been verified.
- Ignore UMCL entirely. Rejected because it is valuable for behavior review,
  timing assumptions, and independent bring-up comparison.

## Consequences

- F28003x development takes an explicit platform-first path before FOC work.
- The team gains a reference baseline without importing board-specific or
  vendor-managed application source.
- Independent tests and review notes are required whenever UMCL informs a
  project-owned implementation.

## Affected Areas

- firmware/common/
- firmware/platforms/
- firmware/boards/
- firmware/apps/
- firmware/toolchains/
- docs/firmware/
