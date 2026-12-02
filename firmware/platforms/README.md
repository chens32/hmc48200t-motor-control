# Firmware Platforms

Platform directories integrate a specific MCU family, its SDK, compiler,
startup code, generated configuration, and peripheral access behind common
contracts.

`ti-c2000-f28003x` is a project-owned, compile-only pre-silicon platform. It
uses the selected base MCU SDK to produce RAM and Flash ELF/MAP artifacts, but
it is not a firmware-supported platform and has no physical peripheral or
power-output configuration.

A platform may use its selected base MCU SDK. It must not import a vendor
reference lab, example project, generated SysConfig output, or EVM board map.
