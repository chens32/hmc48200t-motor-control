# TI C2000 F28003x Pre-Silicon Platform

This platform is a project-owned, compile-only target for `TMS320F280039C`.
It uses C2000Ware `26.01.00.00`, TI C2000 CGT `25.11.1.LTS`, and SysConfig
`1.28.0` through CMake cache variables. No local installation path is stored in
the repository.

The CMake configuration verifies that the supplied C2000Ware installation
contains `device_support/f28003x/common/targetConfigs/TMS320F280039C.ccxml`.
This establishes the intended target device without selecting a debug probe or
creating a target-session configuration.

It does not use a C2000Ware MotorControl SDK lab, EVM map, or generated sample
configuration. The small SysConfig source asks only for device support. The
platform source changes no reset clock, GPIO, ePWM, ADC, pin mux, gate-enable,
or communication peripheral state. It preserves the watchdog through the
project-owned code-start branch, then configures a reset-mode watchdog without
changing pins or power-output peripherals.

SysConfig 1.28 selects the generic `F28003x_100PZ` family and currently reports
an automatic `F280037C` metadata selection. This is also the selector used by
the C2000Ware `empty_sysconfig_100pz` project whose device is
`TMS320F280039C`. The target's intended MCU remains `F280039C` from the board
BOM. The generated output is not linked into the image and does not configure a
pin. Each target post-build verifies an empty generated GPIO pinmux and rejects
generated SysConfig initialization symbols in the final MAP. A debug-session
and hardware review are still required before flashing or peripheral
configuration.

The target compiles the common layer into function subsections and links with
unused-section elimination. This keeps the smoke ELF free of its unused
`request_arm`, `request_start`, and PWM-permission functions; it does not turn
the pre-silicon logical safe-state callback into a physical GPIO action.
The static pre-silicon audit scans C, C++, header, and assembly sources. It
rejects arm/start requests and `ARMED` or `RUNNING` state references in every
application source file, and rejects hardware-configuration APIs anywhere in
the firmware tree. This includes XBAR, CMPSS, SDFM, and DAC APIs that could
otherwise establish protection, comparator, filter, or analog-output behavior.

Build from a clean directory:

```powershell
cmake -S . -B build/f28003x -G "Unix Makefiles" `
  "-DCMAKE_MAKE_PROGRAM:FILEPATH=<TI-CCS-gmake>" `
  "-DCMAKE_TOOLCHAIN_FILE:FILEPATH=firmware/platforms/ti-c2000-f28003x/cmake/ti-c2000-f28003x.cmake" `
  "-DHMC_BUILD_HOST_TESTS:BOOL=OFF" `
  "-DHMC_BUILD_TI_C2000_F28003X:BOOL=ON" `
  "-DHMC_C2000WARE_ROOT:PATH=<C2000Ware-root>" `
  "-DHMC_TI_CGT_ROOT:PATH=<TI-CGT-root>" `
  "-DHMC_SYSCONFIG_CLI:FILEPATH=<SysConfig-cli-bat>"
cmake --build build/f28003x
```

Use the quoted `-D` form above in PowerShell so the `.cmake` toolchain
extension remains part of a single CMake cache argument.

The build writes generated SysConfig files below the build directory and emits
RAM/Flash `.elf` and `.map` artifacts below `build/f28003x/artifacts`. These
artifacts are compile evidence only and must not be flashed before a separate
hardware bring-up review.
