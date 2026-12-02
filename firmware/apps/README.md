# Firmware Applications

Applications compose a compatible common profile, platform, board binding, and
motor or kit configuration. They select behavior but do not redefine board
electrical limits or protection semantics.

`hmc48200t-pre-silicon-smoke` is an output-disabled compile-only bring-up
profile. It reaches only `BOOT`, `SELF_TEST`, and `READY`; it does not request
arm or start, configure physical outputs, run FOC, or define a wire protocol.

Every application source file is statically checked to reject arm/start
requests and `ARMED` or `RUNNING` state references while the project remains in
the pre-silicon phase.
