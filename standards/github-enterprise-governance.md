# GitHub Enterprise Governance Standard

This repository should use GitHub Enterprise controls to enforce the workflow documented in this repository.

## Required Teams

Create or map real Enterprise teams for:

```text
haavk-core
haavk-hardware
haavk-firmware
haavk-manufacturing
haavk-verification
haavk-security
haavk-release-managers
haavk-codex-bot
```

`haavk-codex-bot` should have write access only. It should not have admin, ruleset bypass, or direct protected-branch push permission.

## Empty Repository Bootstrap

If the remote repository has no branches yet, a normal PR into `main` cannot be opened because the base branch does not exist.

Allowed one-time bootstrap:

1. Create the initial governance scaffold locally.
2. Have a core admin review the initial file set.
3. Push the first `main` commit.
4. Immediately enable the active `main` ruleset.
5. Move all subsequent work to branch + PR.

This exception only applies before the first remote `main` branch exists.

## Main Branch Ruleset

Target:

```text
main
```

Required rules:

- Require a pull request before merging.
- Require at least one approval.
- Require approval from CODEOWNERS or required reviewers for owned paths.
- Dismiss stale approvals when new commits change the diff.
- Require approval from someone other than the last pusher.
- Require all conversations to be resolved.
- Require status checks to pass.
- Require `repo-validation`.
- Require branches to be up to date or use merge queue.
- Require linear history.
- Require signed commits where organizational signing is ready.
- Do not allow force pushes.
- Do not allow deletion.
- Do not allow bypassing unless a break-glass workflow is approved.

## Release Branch Ruleset

Target:

```text
release/**
```

Required rules:

- Require pull request.
- Require release-manager approval.
- Require verification approval for kit releases.
- Require status checks.
- Require signed commits.
- Block force push and deletion.

## Critical Path Required Reviewers

Use rulesets or CODEOWNERS to require path-specific review.

```text
/interfaces/**               hardware + firmware
/modules/power-boards/**     hardware + firmware
/modules/control-boards/**   hardware + firmware
/modules/integrated-drives/** hardware + firmware + verification
/firmware/boards/**          firmware + hardware
/kits/**                     hardware + firmware + verification
/verification/**             verification
/manufacturing/**            manufacturing
/release/**                  release managers
/standards/safety.md         core + verification
/standards/fault-handling.md core + verification
/AGENTS.md                   core
```

For safety, protection, release, and interface paths, prefer explicit ruleset required reviewers over relying only on reviewer suggestions.

## Push Ruleset

Enable push protection for all branches where available.

Block or review pushes that contain:

- Private keys.
- `.env` files except `.env.example`.
- Firmware build artifacts outside approved release storage.
- EDA lock, backup, and autosave files.
- Local absolute paths.
- Oversized binary artifacts not tracked by Git LFS.

## Branch Name Restrictions

Allow:

```text
main
codex/*
docs/*
hw/*
fw/*
kit/*
release/*
hotfix/*
```

Block ambiguous task branches such as `test`, `tmp`, `final`, and personal desktop-sync branches.

## Commit Metadata

Recommended commit message prefix:

```text
agent:
docs:
hw:
fw:
kit:
test:
manufacturing:
release:
ci:
```

Enterprise rulesets may enforce this after the initial scaffold is merged.

## Bypass Policy

- Default: no bypass.
- Break-glass bypass may be granted only to a small admin group.
- Bypass events must be reviewed in the audit log.
- Bypass should be PR-only when possible, so the audit trail remains visible.

## Required Checks

Initial required check:

```text
repo-validation
```

Future checks:

- YAML schema validation.
- Firmware build matrix.
- Markdown link check.
- Secret scanning.
- Dependency and license review where software dependencies are added.
- Release artifact consistency check.
