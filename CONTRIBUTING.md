# Contributing

This is a development repository, not an approved motor-drive release.

1. Open an issue describing the scope and affected hardware revision.
2. Use a task branch, such as `codex/description` or `docs/description`; do not commit directly to `main` after bootstrap.
3. Keep reusable control logic separate from physical PWM/ADC/GPIO bindings.
4. Preserve existing copyright and provenance. Do not vendor TI reference labs, proprietary FAST libraries, credentials, hardware captures containing private data, or build outputs.
5. Run the commands in the README and attach sanitized results to the PR.
6. Changes to safety, protection, timing, calibration, Flash layout, or hardware interfaces need explicit human review and target-specific evidence. Host tests are not hardware approval.
7. Do not silently change legacy alpha.31 modules while describing the change as documentation-only.

Use small commits with scopes such as `docs:`, `fw:`, `test:`, and `ci:`. Document unverified behavior and unsupported combinations. No automatic hardware execution is allowed in CI.

No blanket contributor license has been chosen. Before substantial contributions intended for redistribution, resolve the repository license issue with the maintainer.
