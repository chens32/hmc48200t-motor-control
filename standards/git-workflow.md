# Git Workflow Standard

## Branches

```text
main        protected stable line
codex/*     Codex task branches
docs/*      documentation and standards
hw/*        hardware work
fw/*        firmware work
kit/*       kit definition and verification
release/*   release preparation
hotfix/*    urgent fixes
```

## Commit Scopes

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

Examples:

```text
docs: add interface versioning standard
agent: add Codex repository instructions
hw: add power board metadata template
ci: add repository validation workflow
```

## Rules

- Do not commit directly to `main`.
- Do not force-push protected branches.
- All changes intended for `main` must go through PR.
- Prefer squash or rebase merge to keep linear history.
- Do not merge high-risk PRs without explicit human approval.

## Empty Repository Bootstrap

If the remote repository has no branches, one reviewed bootstrap commit may establish `main`. After that, branch protection and rulesets must be enabled and all further changes must use PRs.
