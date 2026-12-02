# Standards Overview

This directory defines the operating rules for the HAAVK motor-control platform.

## Rule Levels

- **Must**: mandatory for work that enters `main`.
- **Should**: expected default; deviations must be explained in the PR.
- **May**: allowed optional practice.

## Core Standards

- `requirements.md`: define target use before design starts.
- `naming.md`: module, kit, interface, branch, and release names.
- `module-lifecycle.md`: concept to EOL status flow.
- `interface-versioning.md`: interface compatibility rules.
- `compatibility.md`: compatibility states and evidence requirements.
- `safety.md`: high-level safety rules.
- `firmware-layering.md`: reusable and hardware-bound firmware boundaries.
- `verification.md`: verification evidence and pass criteria.
- `git-workflow.md`: branch, commit, PR, and release flow.
- `agent-workflow.md`: Codex and AI-agent workflow.
- `github-enterprise-governance.md`: GitHub Enterprise rulesets, reviewers, bypass, and protected paths.

## Enterprise Enforcement

The documentation in this directory must be backed by GitHub Enterprise controls:

- repository rulesets
- branch protection
- required reviewers
- CODEOWNERS
- required status checks
- restricted bypass permissions
- audit log review for privileged actions
