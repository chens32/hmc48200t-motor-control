# HMC48200T Rev A Pre-Silicon Evidence-Blocking Revalidation

## Scope

This record covers the v2 pre-silicon I/O contract and the corresponding
output-disabled HMC48200T Rev A board map. It is compile, source, and export
cross-check evidence only. It does not establish a physical pinout, an
electrical default level, a target-debugger procedure, firmware support, or
any board capability.

## Change Under Test

The v2 contract separates the quality of source evidence from permission to
configure a signal:

- all 38 recorded board signals have `configuration_status: blocked`;
- source-derived package-pad/net-label observations are marked
  `design_derived_unverified` or `insufficient` rather than usable bindings;
- unproven boolean polarities are `unconfirmed`;
- every MCU-driven output has `power_on_default: unconfirmed`; and
- every current signal failure state resolves to `no_configuration`.

A nominal simulated input snapshot therefore reports
`configuration_invalid`, rather than `safe_snapshot`, until a board output
configuration is proven and explicitly made available. Concrete simulated
input failures retain their existing, more specific fault priority.

Every simulated board snapshot, including the null snapshot, runs both arm
and start requests after a successful host-only self-test transition. Because
output control is unavailable, the arm request remains `HMC_E_NOT_READY`; the
subsequent start request remains `HMC_E_INVALID_STATE` from `READY`, and PWM
permission remains false. This is a host-only state-machine assertion, not a
physical output action.

The source map and verifier reject any pre-silicon entry that attempts to
become configurable, omits a blocker, or gives an MCU-driven output a concrete
power-on default.

The verifier also checks the v2 record semantics per signal: MCU endpoint
status remains `design_derived_unverified` or `blocked`, an MCU-driven output
keeps an `unconfirmed` default, an input keeps `not_applicable`, and every
external connector signal keeps `connector_semantics: unconfirmed`. It rejects
real `MCAN_*` configuration calls together with the existing communication and
output-peripheral guards. These checks prevent a documentation-only edit from
silently granting an unproven hardware property.

The same verifier also preserves the controlled first-board test package: all
nine planned steps and each execution-record section must retain preconditions,
measurement points, pass criteria, a decision, stop/recovery, and raw-evidence
fields. This is documentation integrity only; it does not record or authorize
hardware execution.

The verifier also requires the contract envelope to retain its single
`draft_unverified` status, its `configuration_permission: false` and
`output_control_available: false` scope fields, and its blocked physical
connector state. The module metadata must remain a `concept` with unverified
verification and output control unavailable. The separately recorded
low-voltage JTAG preflight must retain its non-gating status and its explicit
warning that `BOOT24=1` and `BOOT32=1` select Flash boot rather than an
output-disabled state. These checks preserve the safety boundary of existing
evidence; they do not perform or authorize hardware operations.

## Design Evidence Boundary

- Canonical design source: JLCEDA `Main`, Rev A.
- Direct source evidence available to this record: the limited read-only Main
  MCP audit dated 2026-07-16, which recorded component pins and named-net
  labels only.
- Cross-checks: the dated 2026-07-15 ODB++, BOM, and pick-and-place exports.
- New direct Main/P301 read: not performed. No JLCEDA schematic MCP tool was
  callable during this revalidation, so no source field was promoted.

The export verifier passed against the recorded design-export directory. This
cross-check does not replace a direct, pin-by-pin Main and connector review.

## Executed Checks

| Check | Result |
| --- | --- |
| `python -B tools/validate_repo.py` | Pass |
| `python -B tools/verify_pre_silicon_platform.py` | Pass |
| `python -B -m unittest discover -s tools/tests` | Pass, 15 tests at the initial evidence-blocking run; 30 tests after the follow-on safety-guard additions on the current branch |
| `python -B tools/verify_hmc48200t_design_exports.py --hardware-root <2026-07-15-export-directory>` | Pass |
| Clean GCC host build and `ctest --output-on-failure` | Pass, 2/2 test executables |
| Clean TI C2000 RAM and Flash build | Pass |
| Target post-build SysConfig and map audit | Pass for RAM and Flash artifacts |
| `git diff --check` | Pass |

The target build used C2000Ware `26.01.00.00`, TI CGT
`25.11.1.LTS`, and SysConfig `1.28.x`. SysConfig retained its known generic
F28003x metadata warning; generated files remain outside the linked artifact,
and the post-build verifier confirmed that neither artifact selects a pinmux,
uses generated initialization, or retains an arm/start/PWM-permission path.

## No Hardware Action

This revalidation did not attach a debugger, reset the target, access memory,
load RAM, program Flash, configure a peripheral, enable PWM or `GDRV_EN`,
energize the high-voltage bus, attach a motor, or execute an electrical test.
The separate JTAG integrity observation remains limited by its own record and
does not satisfy a first-board test-plan step.

## Remaining Gates

- Direct, pin-by-pin `Main` and connector evidence for every endpoint,
  direction, polarity, voltage domain, and power-on default.
- Human review of this interface/safety change and the active pull request.
- A reviewed target-access procedure before any debugger connection that can
  reset or modify target state.
- Controlled execution of the first-board plan from low voltage and
  output-disabled conditions.
- Real verification before claiming bus current, phase current, thermal,
  protection, communication, sensing, or motor-control capability.
