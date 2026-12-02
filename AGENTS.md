# Agent Instructions

These rules apply to Codex and other AI agents working in this repository.

## Project Goal

Build a modular motor-control platform made of reusable control boards, power boards, integrated drive boards, peripheral modules, firmware profiles, and verified kits.

## Hard Rules

- Do not commit directly to `main` or `release/*`.
- Create a task branch before committing. Codex-created branches use `codex/` unless the user requests another prefix.
- Do not mark a module or kit as compatible without evidence.
- Do not mark an unverified combination as `supported` or `release_approved`.
- Do not mix reusable motor-control logic with board-specific PWM, ADC, GPIO, protection, timing, or calibration bindings.
- Do not change interface pinout, signal polarity, voltage range, or protection semantics without updating the interface version and affected compatibility records.
- Do not store secrets, production credentials, vendor account data, private keys, or plaintext unlock materials.
- Do not modify generated manufacturing artifacts without also updating or identifying the source design files.
- Do not copy, vendor, or directly modify vendor reference-lab or example source in this repository. Use external reference material only unless a human-approved ADR, licensing review, and provenance record explicitly change this rule.
- Do not merge PRs that affect safety, hardware interfaces, protection behavior, firmware board bindings, calibration, manufacturing, or releases without explicit human approval.

## Required Startup Context

For non-trivial work:

1. Read this file.
2. Read `ai_context/project-memory.md`.
3. Read the relevant standard under `standards/`.
4. Inspect the current worktree before editing.

## Directory Ownership

- `interfaces/`: electrical and logical contracts between modules.
- `modules/`: individual control boards, power boards, integrated drives, and peripherals.
- `kits/`: verified combinations only.
- `firmware/common/`: reusable control logic.
- `firmware/platforms/`: MCU, SDK, HAL, and generated platform configuration.
- `firmware/boards/`: board-specific bindings.
- `firmware/apps/`: kit-level applications and profiles.
- `verification/`: test plans, reports, and evidence.
- `manufacturing/`: BOM, assembly, production test, and traceability guidance.
- `ai_context/`: durable decisions, registries, and project memory.

## Required Updates

- Adding a module requires updating `ai_context/module-registry.md`.
- Adding or changing a kit requires updating `ai_context/compatibility-matrix.md`.
- Changing an interface requires updating affected modules, kits, and compatibility records.
- Changing board-level firmware bindings requires stating affected hardware revisions.
- Making a durable design decision requires an ADR in `ai_context/decisions/`.
- Changing safety, protection, calibration, manufacturing, or release behavior requires explicit verification notes.

## Verification Expectations

- Documentation-only changes: run `python tools/validate_repo.py`.
- Module metadata changes: validate `module.yaml` fields and registry entries.
- Interface changes: validate interface references and update affected compatibility records.
- Firmware changes: build or explain why build was not possible.
- Kit changes: update verification checklist and compatibility matrix.
- Safety/protection changes: require human review and test evidence before release.

## Git Behavior

- Use small, intentional commits.
- Use conventional scopes from `standards/git-workflow.md`.
- Open a PR for every completed task intended for `main`.
- Report changed files, verification run, and unresolved risks before asking for merge.
- Codex may create PRs, but high-risk PRs must not be self-merged by Codex.
