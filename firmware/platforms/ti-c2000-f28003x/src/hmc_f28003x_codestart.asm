; Project-owned F28003x pre-silicon reset entry.
;
; Do not disable the watchdog here. The platform bootstrap configures and
; services the reset-mode watchdog before entering the smoke loop.

    .ref _c_int00
    .global code_start

    .sect "codestart"
    .retain

code_start:
    LB _c_int00

    .end
