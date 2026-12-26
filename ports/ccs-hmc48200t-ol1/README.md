# HMC48200T Rev A: OL1 revision 2

This is a source comparison for firmware `0.1.0-rc.38.7-ol1`, not a CCS project or
a firmware release. Unlike the output-disabled SDK target, the original OL1
application can drive a power stage. The root CMake build does not use these files.

## Reading the changes

Compare files of the same name in [alpha.31](../ccs-hmc48200t-alpha31/src_board/)
and [OL1](src_board/). An absent file in OL1 does **not** mean it was deleted.

| Area | Start here |
| --- | --- |
| State transitions and startup checks | [Run stages](src_board/hmc48200t_run.c), [startup](src_board/startup37.h), [angle check](src_board/angle35.h) |
| Current sensing and fault handling | [Safety logic](src_board/hmc48200t_safety.c), [sample checks](src_board/sense38.h) |
| Configuration and motor parameters | [Configuration](src_board/hmc48200t_config.c), [motor](src_board/hmc48200t_motor.c) |
| Protocol and trace capture | [Diagnostics](src_board/hmc48200t_diag.c), [trace data](src_board/trace37.h), [capture](src_board/capture37.inc), [trace queries](src_board/diag37.inc) |

[The manifest](sources.json) lists 26 project-owned inputs checked against the
original build inventory. The 14 new or modified files live here. The other 12
refer to unchanged alpha.31 sources. Each entry records the original byte hash
(`input_sha256`) and the published file hash with LF endings (`lf_sha256`).
Newly imported files also have trailing whitespace removed. The repository's
[bootstrap manifest](../../docs/source-snapshot.json) remains a historical record.

The vendor application, HAL, SDK, libraries, project settings, linker environment
and generated images are excluded. The manifest verifies file identity, not
reproducibility of the original executable. The [COM5 monitor](../../tools/hmc_com5/)
checks protocol fields, not the flash image.

## Verification limits

No flash, readback, independent phase-current check, hardware stop test or motor
run is established here. A reported 12.246 A reading has not been independently
corroborated. Do not treat the reading as a calibration reference or infer that
the cause has been resolved. Changes to startup, sampling and protection require
human review and board-specific evidence before any integration. See
[verification status](../../docs/verification-status.md) and [safety](../../SAFETY.md).
