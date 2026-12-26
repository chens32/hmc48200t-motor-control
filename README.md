# HMC48200T Motor Control

Firmware and diagnostic tools for the **TI F280039C / DRV8353** motor controller.
This repository contains a portable SDK, two collections of board-specific CCS
source files, and a Windows serial monitor. **It is not a flashable firmware
release or a hardware-qualified drive.**

## Where to start

| Goal | Source | What works here |
| --- | --- | --- |
| Test state transitions, parameters and faults | [Common firmware](firmware/common/) and [host tests](firmware/tests/) | Build and run on a development computer. |
| Review Rev A hardware assumptions | [Board binding](firmware/boards/hmc48200t-rev-a/) | Signal configuration remains blocked pending direct hardware review. |
| Check target compilation | [F28003x platform](firmware/platforms/ti-c2000-f28003x/README.md) | Compile-only target. It does not configure power outputs. |
| Compare CCS development revisions | [alpha.31](ports/ccs-hmc48200t-alpha31/) and [OL1 rev.2](ports/ccs-hmc48200t-ol1/) | Project-owned fragments only. Neither port is part of the SDK build. |
| Inspect OL1 controller reports | [COM5 monitor](tools/hmc_com5/) | Windows dashboard for telemetry and explicit disarm requests. No motion controls. |

The original OL1 application can drive a power stage. The SDK's output restrictions
do **not** describe that separate application. Neither collection of CCS files
provides a complete vendor project, a working FOC demonstration or a verified
motor identification procedure.

## Run the offline checks

Use Python 3.10 or newer, CMake 3.20 or newer and a C99 compiler. Run these
commands from the repository root. No board, serial port, Qt installation or TI
toolchain is needed.

```sh
python -m unittest discover -s tools/tests
python tools/validate_repo.py
python tools/verify_pre_silicon_platform.py
cmake -S . -B build/host -DHMC_BUILD_HOST_TESTS=ON
cmake --build build/host --config Debug
ctest --test-dir build/host -C Debug --output-on-failure
```

The Python tests cover repository checks, the OL1 source inventory and the
monitor's handling of recorded-format test messages. CTest exercises portable C
code and the Rev A board model. These checks do not test real ADC inputs, PWM
signals, protection timing, flash programming or motor behavior. For a separate
TI cross-build, see the [platform guide](firmware/platforms/ti-c2000-f28003x/README.md).

## Hardware status

The design targets a 20–60 V DC bus (48 V nominal), 50 A continuous bus current
and 200 A peak phase current. **These are design targets, not verified ratings.**
A reserved interface does not establish protocol support.

- The pre-silicon target must not be used to start a motor. Pin mapping, signal
  polarity, voltage domains and reset behavior still require physical checks.
- The [safety guide](SAFETY.md) specifies a current-limited 24 V starting point
  for separately authorized bench work. It is not a substitute for verifying
  connections, disabled outputs, protection and stored bus energy.
- Changes to protection, calibration, flash layout or board bindings require
  a named hardware revision, evidence and human review. Historical reports and
  host tests do not establish current hardware readiness or short-circuit limits.

See [verification status](docs/verification-status.md) for the remaining gaps.
No controller was programmed, armed or run as part of this publication.

## Source history and licensing

The [bootstrap inventory](docs/source-snapshot.json) records the original SDK and
alpha.31 imports. The [OL1 inventory](ports/ccs-hmc48200t-ol1/sources.json)
identifies the later files and the unchanged alpha.31 dependencies. The original
Git history, private configuration, vendor reference labs, TI FAST libraries and
generated firmware images are not included.

No repository-wide license has been selected. Existing file-specific notices
remain in effect. See [NOTICE.md](NOTICE.md) for provenance and licensing.

## Contributing

Report defects in [Issues](https://github.com/chens32/hmc48200t-motor-control/issues)
and propose changes to `main` by pull request. For sensitive reports, follow
the [security policy](SECURITY.md).

[Contribution guide](CONTRIBUTING.md) · [Engineering standards](standards/) ·
[Verification records](verification/) · [Changelog](CHANGELOG.md) ·
[Maintenance](docs/maintenance.md)
