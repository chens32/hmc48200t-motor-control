# Hardware Boundary

The canonical hardware source is the JLCEDA `Main` schematic. The
[Main MCP audit](../../../../verification/hmc48200t-rev-a-main-mcp-audit.md)
records its read-only source snapshot. Dated ODB++, BOM, and pick-and-place
exports cross-check package pads and named nets but do not replace an
authoritative source netlist or pin-by-pin connector review.

No source design file, manufacturing release, physical pinout, electrical
rating, component thermal validation, or board bring-up result is stored here.
PWM, DRV SPI clock, eQEP/Hall, JTAG/P301, and external connector endpoints
remain blocked or unverified.
