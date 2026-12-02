# HMC48200T alpha.31 project-specific CCS modules

These `src_board/hmc48200t*.c` and `.h` files were copied byte-for-byte from the local `0.1.0-alpha.31` working tree, including uncommitted development work. Import hashes and the original base commit are in `docs/source-snapshot.json` at the repository root. The accompanying diagnostics note is historical, not a new test report.

This directory is **not a complete CCS project** and is intentionally **not linked into the root CMake firmware build**. The vendor HAL/control application sources, drivers, SDK libraries, compiler, linker environment, IDE configuration, and generated images are not distributed. Some includes and integration points are consequently unresolved by design.

The modules cover HMC-specific configuration, diagnostics, fault handling, IBUS snapshot capture, HFI, motor setup, and run stages. Their presence does not establish a working or approved motor-control implementation in this public snapshot. The modular SDK's configuration-blocked safety gates are unchanged.

Do not flash these fragments, disable protection, or merge them into the SDK to bypass evidence gates. Integration requires a separate documented architecture/provenance review and explicit hardware validation. No live-device scripts or legacy flashing commands are provided here.
