# Toolchain Standard

Tool versions affect reproducibility.

## Required Tool Records

- EDA tool and version.
- MCU SDK version.
- Compiler version.
- Programmer or flashing tool version.
- Code-generation tool version.
- Python or Node tooling version where used.

## Rules

- Release builds must record toolchain versions.
- Generated files must identify generation source where possible.
- Toolchain upgrades require at least documentation and build verification.

