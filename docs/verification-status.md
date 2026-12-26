# Verification status

## What this publication can establish

- Source snapshot identity and per-file import SHA256 values.
- Repository validator and pre-silicon boundary checks.
- Python regression tests and portable C host-test results, when linked to their actual run.

The [OL1 tests](../tools/tests/test_ol1.py) check the published file hashes and exercise protocol handling with synthetic serial replies. They do not open COM5. A disarm acknowledgement is not a measurement of power-stage or shaft state. The previously reported 12.246 A reading remains unconfirmed; independent phase-current measurements and hardware stop verification are outstanding.

Check the CI run for the specific revision under review. Older files under `verification/` are historical design/test records, not proof of current hardware state.

## Not established by this publication

- A complete build or binary equivalence of either the alpha.31 or OL1 CCS application.
- Correct physical PWM/ADC pin configuration, protection timing, gate-drive operation, Flash loading, or any live commissioning result.
- Working FOC, motor identification, encoder/Hall feedback, CAN/CAN-FD/RS485 communication, rated current, thermal endurance, or short-circuit survival.
- Licensed redistribution of omitted vendor SDK/lab sources or binary libraries.

The SDK remains output-disabled and configuration-blocked. Legacy fragments are not part of the root CMake build. No hardware is accessed during publication. Do not tag a production release until the missing review and target evidence have been completed.
