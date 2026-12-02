# Requirements Standard

Every module and kit must have explicit requirements before design work starts.

## Required Fields

- Target module or kit ID
- Architecture: split modules or integrated drive
- Target voltage and current range
- Target motor type
- Control method
- Environment and thermal assumptions
- Mechanical constraints
- Connector constraints
- Cost target if known
- Required interfaces
- Required firmware profile
- Required verification level
- Explicitly unsupported cases

## Rules

- Requirements must distinguish target capability from verified capability.
- Integrated-drive requirements must state DC bus current limits separately from phase-current RMS capability.
- Requirements must list assumptions that affect safety or compatibility.
- A kit cannot move beyond `concept` without requirements.
- Changing requirements after design start requires a change-control record.
