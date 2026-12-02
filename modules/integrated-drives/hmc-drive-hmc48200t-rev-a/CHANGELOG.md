# Changelog

## Unreleased

- Added the concept-only HMC48200T Rev A module record linked to the
  output-disabled pre-silicon firmware and draft I/O contract.
- Replaced the active pre-silicon I/O reference with v2, which separates
  design-derived evidence from configuration permission and blocks every
  signal pending direct Main and connector proof.
- Made a nominal board input snapshot report `configuration_invalid` while
  output configuration is blocked, without obscuring a more specific simulated
  input fault.
