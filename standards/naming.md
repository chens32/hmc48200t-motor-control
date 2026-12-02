# Naming Standard

Names must be stable, searchable, and encode the minimum useful identity.

## Module Names

```text
hmc-ctrl-<mcu-or-family>-rev-<letter>
hmc-pwr-<bus-voltage>-<current>-<topology>-rev-<letter>
hmc-drive-<bus-voltage>-<current-or-bus-current>-<control-mode>-rev-<letter>
hmc-per-<function>-<variant>-rev-<letter>
hmc-kit-<bus-voltage>-<current>-<control-mode>-rev-<letter>
```

Examples:

```text
hmc-ctrl-f28003x-rev-a
hmc-pwr-48v-20a-3ph-rev-a
hmc-drive-48v-bus25a-foc-beta-rev-a
hmc-per-encoder-abz-rev-a
hmc-kit-48v-20a-foc-rev-a
```

## Integrated Drive Names

Use `hmc-drive-*` for a single-board drive that combines control and power-stage functions.

Recommended beta-test pattern:

```text
hmc-drive-48v-bus25a-foc-beta-rev-a
```

Use `bus25a` only when the project identity is a DC bus current test target. Use the electrical fields in `module.yaml` to separately state continuous phase current RMS, short-time phase current RMS, sense range, and hardware trip threshold.

For production-oriented drive IDs, prefer the primary continuous phase-current RMS capability:

```text
hmc-drive-48v-40a-foc-rev-a
```

## Interface Names

```text
hmc-if-power-v1
hmc-if-encoder-abz-v1
hmc-if-hall-v1
hmc-if-dc-bus-v1
```

## Branch Names

```text
codex/<task>
docs/<task>
hw/<module-or-task>
fw/<module-or-task>
kit/<kit-or-task>
release/<version>
hotfix/<issue>
```

## Rules

- Use lowercase directory names.
- Use hyphens, not spaces or underscores.
- Do not encode temporary status in IDs.
- `beta` may be used in an integrated-drive or kit ID when the board is intentionally a beta-test artifact.
- Hardware revision is not a substitute for production batch.
- Current in `hmc-pwr-*` and production-oriented `hmc-drive-*` names defaults to continuous phase current RMS unless explicitly prefixed with `bus`.
