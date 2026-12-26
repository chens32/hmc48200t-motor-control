# HMC48200T Motor Control

HMC48200T is a motor-control firmware project for the **TI F280039C** microcontroller
and **DRV8353** gate driver. You can build and test the portable C code on a
computer without connecting a board. The [Windows COM5 monitor](tools/hmc_com5/)
is optional and is not required for these tests.

**This is a development snapshot, not a flashable firmware release.** The Rev A
board configuration remains blocked pending hardware review. The F28003x target
is for compilation only and does not configure power outputs.

## Run the host tests

You need Python 3.10 or newer, CMake 3.20 or newer, and a C99 compiler.
From the repository root, run:

```sh
python -m unittest discover -s tools/tests
python tools/validate_repo.py
python tools/verify_pre_silicon_platform.py
cmake -S . -B build/host -DHMC_BUILD_HOST_TESTS=ON
cmake --build build/host --config Debug
ctest --test-dir build/host -C Debug --output-on-failure
```

The Python checks validate the repository structure, pre-silicon output
restrictions and OL1 source inventory. They also test the monitor with
synthetic replies, without opening a serial port. CTest exercises the common firmware and Rev A board model.
Neither suite verifies physical ADC readings, PWM signals, protection timing,
flash programming or motor behavior.

## Explore the source

| Component | What to look for |
| --- | --- |
| [Common firmware](firmware/common/) | Portable state machine, parameters and fault handling |
| [Rev A board binding](firmware/boards/hmc48200t-rev-a/) | Board-specific configuration and the hardware evidence it requires |
| [F28003x platform](firmware/platforms/ti-c2000-f28003x/README.md) | Compile-only target and external TI toolchain requirements |
| [Host tests](firmware/tests/) | C tests that run without the controller |
| [alpha.31 CCS sources](ports/ccs-hmc48200t-alpha31/) | Project-specific source fragments and diagnostic notes, separate from the SDK build |
| [OL1 rev.2 CCS sources](ports/ccs-hmc48200t-ol1/) | Changes relative to alpha.31, including diagnostics, startup and current sensing |
| [COM5 monitor](tools/hmc_com5/) | Windows dashboard for telemetry, fault status and explicit disarm requests. No motion controls. |
| [Tools](tools/), [standards](standards/) and [verification](verification/) | Validation scripts, engineering rules and historical test records |

The CCS fragments are not a complete project. This snapshot does not provide
a verified field-oriented control (FOC) demonstration or motor identification
procedure. The original OL1 application can drive a power stage. The SDK's
output restrictions do not apply to that separate application. Neither CCS
port is linked into the SDK build.

## Hardware status

| Design parameter | Target |
| --- | ---: |
| DC bus voltage | 20–60 V |
| Nominal bus voltage | 48 V |
| Continuous bus current | 50 A |
| Peak phase current | 200 A |

These are **design targets, not verified ratings**. A reserved interface does
not imply that its communication protocol is implemented.

- Do not use the pre-silicon target to start a motor. Pin mapping, polarity,
  voltage domains and reset behavior still require direct hardware checks.
- The [safety guide](SAFETY.md) specifies a current-limited 24 V starting point
  for separately authorized bench work. Keep PWM and gate drive disabled until
  connections and the disabled state have been verified.
- Switching off the supply does not confirm that the bus capacitors have
  discharged. Verify residual voltage before wiring or servicing the board.
- Protection, calibration, flash layout and board-binding changes require the
  hardware revision, supporting evidence and human review.

See [verification status](docs/verification-status.md) for outstanding checks.
A successful build or historical test does not establish rated power, thermal
performance or short-circuit protection.

## Source history and licensing

The [source inventory](docs/source-snapshot.json) records the origin and SHA-256
hashes of the initial imports. The [OL1 inventory](ports/ccs-hmc48200t-ol1/sources.json)
lists 14 new or changed files and 12 unchanged alpha.31 dependencies.
The snapshot excludes the original Git history,
credentials, personal settings, TI FAST binaries, vendor reference labs and
generated firmware images.

No repository-wide license has been selected. Existing copyright notices and
file-specific terms remain in effect. See [NOTICE.md](NOTICE.md).

## Contributing

Report bugs in [Issues](https://github.com/chens32/hmc48200t-motor-control/issues)
and propose changes to `main` through a pull request. For sensitive reports,
follow the [security policy](SECURITY.md).

[Contribution guide](CONTRIBUTING.md) · [Changelog](CHANGELOG.md) ·
[Maintenance guide](docs/maintenance.md)
