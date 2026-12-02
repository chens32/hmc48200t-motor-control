# CI Validation Standard

CI enforces baseline repository health. It does not replace engineering review.

## Required Baseline Checks

- Required files exist.
- Required standards exist.
- Templates contain required fields.
- Integrated-drive directory and template exist.
- Interface references point to known interface files where practical.
- Markdown files do not contain obvious local absolute paths.
- Secrets and private keys are not committed.

## Future Checks

- Full YAML schema validation.
- Firmware build matrix.
- Markdown link checking.
- Generated manufacturing artifact consistency.
- Ruleset drift audit.
