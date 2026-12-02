# Repository maintenance

Maintainer: `@chens32`.

- `main` is the development baseline, not a hardware-approved release.
- After the empty-repository bootstrap, submit changes through a PR and require both `repo-validation` and `firmware-host-tests`.
- Block force pushes and branch deletion, keep a linear history, and automatically remove merged task branches.
- A personal maintainer may need to recruit an independent reviewer for safety-impacting changes; code ownership alone does not provide independent safety approval.
- CI has read-only repository permissions, bounded jobs, SHA-pinned official Actions, and no hardware access or deployment credentials.
- Dependabot proposes GitHub Actions updates monthly; proposals are not automatically merged.
- Use Issues for license selection, vendor-dependency/integration work, and hardware-verification gates. Do not claim those tasks are complete merely because this repository is public.
- No release tag, downloadable firmware, ongoing scheduled agent maintenance, or live-device automation is created by the initial publication.

The repository's inherited Enterprise governance standards describe desired policy. They do not imply an Enterprise plan or access to an organization team. Active ownership is in `.github/CODEOWNERS`; GitHub API readback is the source of truth for actually enabled branch rules.
