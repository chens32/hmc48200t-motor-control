# Firmware Build and Release Standard

Firmware releases must be traceable.

## Required Release Metadata

- Git commit.
- Toolchain version.
- SDK version.
- Board ID and hardware revision.
- Kit ID where applicable.
- Firmware profile.
- Build configuration.
- Known limits.

## Rules

- Binary artifacts do not replace source and configuration.
- Release firmware must be reproducible or the build limitations must be documented.
- Firmware released with a kit must match the kit verification record.

