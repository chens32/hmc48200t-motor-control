# Connector Policy

Connectors are part of the interface contract.

## Required Documentation

- Connector family and part number.
- Pin count and keying.
- Current and voltage rating.
- Mating connector.
- Pinout.
- Mechanical orientation.
- Misplugging risk.

## Rules

- Safety-critical connectors should be keyed or otherwise protected against incorrect insertion.
- Connector pinout changes require interface major version update.
- Power connectors must be rated with margin for target use.
- Debug connectors must not expose unsafe control without documentation.

