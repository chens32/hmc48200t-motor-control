# Firmware

Firmware is split by reuse boundary.

```text
common/      portable control, safety, parameter, and diagnostic logic
platforms/   MCU SDK, compiler, HAL, startup, and generated configuration
boards/      board-specific pin, ADC, PWM, trip, protection, and calibration data
apps/        application profiles that compose a board and platform
tests/       host tests for portable common code
toolchains/  versioned toolchain records without machine-local paths
```

SDK v0 provides portable common code, host tests, a design-derived HMC48200T
Rev A binding, and a compile-only TI C2000 F28003x target. The target emits
pre-silicon RAM and Flash artifacts only; it does not configure or enable a
power output. In particular, `common/` must not include an MCU SDK header or
board-specific electrical value.

Vendor reference labs, including the C2000Ware MotorControl SDK Universal Motor
Control Lab, remain external reference material and are not source dependencies
of this repository.

For host validation:

```powershell
cmake -S . -B build/host -DHMC_BUILD_HOST_TESTS=ON
cmake --build build/host --config Debug
ctest --test-dir build/host -C Debug --output-on-failure
```

See `standards/firmware-layering.md` and the SDK ADRs in
`ai_context/decisions/`.

For the isolated F28003x pre-silicon target, see
[`platforms/ti-c2000-f28003x/README.md`](platforms/ti-c2000-f28003x/README.md).
The build requires locally installed TI tools passed as CMake cache variables;
their paths are never stored in the repository.
