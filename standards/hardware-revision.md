# Hardware Revision Standard

Hardware revisions track physical design changes that affect behavior, manufacturing, verification, or compatibility.

## Revision Format

```text
rev-a
rev-b
rev-c
```

`module.yaml` stores this as:

```yaml
hardware_rev: A
```

## Requires New Revision

- Schematic change affecting function, safety, protection, sensing, or power.
- PCB layout change affecting current path, thermal performance, sensing, isolation, or EMC.
- BOM change affecting electrical behavior, rating, tolerance, safety, or thermal margin.
- Connector or pinout change.
- Protection threshold or polarity change.
- Calibration-affecting component change.

## Does Not Usually Require New Revision

- Documentation-only edits.
- Silkscreen typo that does not affect assembly or operation.
- Alternate part addition already covered by approved AVL policy.

## Rules

- Every hardware revision requires a changelog entry.
- A new revision may require retesting even when the interface ID does not change.
- A production batch is not a hardware revision.

