# Verification

Verification records define what was tested, under which limits, with which hardware revision and firmware commit.

Use `templates/verification-checklist.md`.

See:

- `standards/verification.md`
- `standards/verification-levels.md`
- `standards/test-data.md`

Current compile-only evidence is recorded in
[`hmc48200t-rev-a-pre-silicon.md`](hmc48200t-rev-a-pre-silicon.md). It is not
hardware, release, or compatibility approval.

The v2 configuration-blocking contract was revalidated in
[`hmc48200t-rev-a-evidence-blocking-2026-08-02.md`](hmc48200t-rev-a-evidence-blocking-2026-08-02.md).
It retains the same pre-silicon boundary and records no hardware action.

The controlled first-board procedure is defined in
[`hmc48200t-rev-a-first-board-test-plan.md`](hmc48200t-rev-a-first-board-test-plan.md).
It is a planned procedure and has not been executed.

The matching blank execution record is
[`hmc48200t-rev-a-first-board-test-record-template.md`](hmc48200t-rev-a-first-board-test-record-template.md).
It is not test evidence until completed with raw evidence references.

The limited 2026-08-01 JTAG preflight is recorded separately in
[`hmc48200t-rev-a-low-voltage-jtag-preflight-2026-08-01.md`](hmc48200t-rev-a-low-voltage-jtag-preflight-2026-08-01.md).
It was out of sequence and is explicitly not a pass of any controlled
first-board test-plan step.
