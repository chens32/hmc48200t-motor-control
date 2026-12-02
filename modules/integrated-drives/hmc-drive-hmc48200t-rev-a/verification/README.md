# Verification Boundary

The available evidence is pre-silicon only:

- [Main MCP source audit](../../../../verification/hmc48200t-rev-a-main-mcp-audit.md)
- [pre-silicon verification record](../../../../verification/hmc48200t-rev-a-pre-silicon.md)
- [controlled first-board plan](../../../../verification/hmc48200t-rev-a-first-board-test-plan.md)
- [blank first-board test record](../../../../verification/hmc48200t-rev-a-first-board-test-record-template.md)
- [low-voltage JTAG preflight](../../../../verification/hmc48200t-rev-a-low-voltage-jtag-preflight-2026-08-01.md)

The plan and record are not executed test evidence. The only hardware
observation is the separately recorded 3.3 V `dbgjtag` IR/DR integrity scan;
it is non-gating and did not reset the target or exercise a controlled plan
step. Flashing, power, communication, protection, motor, and thermal tests
remain unperformed.
