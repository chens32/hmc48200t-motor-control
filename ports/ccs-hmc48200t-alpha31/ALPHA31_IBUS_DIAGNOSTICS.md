# Alpha.31 IBUS shutdown diagnostics

Affected binding: HMC48200T Rev A, F280039C, BL5v2 Flash. This is a bench
candidate. Hardware reproduction and target timing measurements remain required.

Alpha.31 retains the alpha.30 startup-clear correction and adds evidence for the
first IBUS-triggered shutdown. It does not change the 24 V test supply requirement,
protection thresholds, strict `fabsf(Ibus_A) * 1000.0f > ibusStop_mA` comparison,
software/hardware-only selection, current qualification counts, or shutdown
control flow. The existing fault latch disables PWM before new snapshot stores.
HAL metadata bookkeeping adds instructions to the acquisition path; target ISR
execution time has not yet been measured for this candidate.

## Protocol

`hello` retains protocol 7, reports `fw=0.1.0-alpha.31`, and adds
`ibus_snapshot=1`. `fault ibus` is a read-only command accepted only while
DISARMED, does not refresh an ARM lease, and returns `ERR code=armed` while armed.

With no published snapshot: `OK cmd=fault_ibus valid=0`.

With a snapshot: `OK cmd=fault_ibus valid=1 src=1 seq=... raw=... off_f32=0x...
sf_f32=0x... i_f32=0x... limit_ma=...` (one CRLF-terminated ASCII line).

| Field | Meaning |
| --- | --- |
| `valid` | 1 only after an IBUS shutdown has published all fields |
| `src` | 1 = FAST protection in the current control ISR; 2 = background safety scan |
| `seq` | uint32 HAL IBUS conversion count, wraps modulo 2^32; includes calibration and idle conversions, not the telemetry millisecond counter |
| `raw` | The uint16 ADC result used in that exact conversion, read once by HAL |
| `off_f32` | Full IEEE 754 float32 bits of the offset used for that conversion, in ADC counts |
| `sf_f32` | Full float32 bits of the unchanged scale 0.08056640625 A/count |
| `i_f32` | Full float32 bits of the signed current in A used by the protection comparison |
| `limit_ma` | The active IBUS trip threshold in mA |

Decode the hex fields as uint32 bit patterns, not numeric float casts. The
conversion remains `(float32(raw) - offset) * scale`. Offset metadata is sampled
with the HAL result, so later calibration or ADC conversions cannot change it.
The background scan copies the same sample and current inside its existing IRQ
critical section; its later commit excludes an ISR writer. The FAST path uses
that ISR's HAL sample and does not read ADCRESULT again. First publication wins,
including a FAST publication before a background commit. `valid` is written last.

The payload survives DISARM, motor ID abort/discard, and subsequent faults. Only
boot initialization and a successful explicit `fault clear` invalidate it. A
failed clear leaves it intact. Generic auto recovery does not invalidate it.
This is the **first IBUS shutdown** snapshot: an over-limit disarmed precheck that
does not latch a shutdown does not publish it. `valid=0` therefore does not prove
that every past IBUS sample was below the threshold. Read the snapshot before
clearing the fault. No motor profile or persistent config is written by it.

## Layout and build

Four read-only formatters (`diagPrintIbusFault`, `diagPrintRunConfig`,
`diagPrintAdc`, `diagPrintHello`) occupy `.hmc_readonly_diag` in previously unused
Bank0 sector 0 space from 0x080008. The codestart reservation remains at 0x080000
through 0x080007. No ISR, shutdown routine, or Flash writer is assigned to this
new section; Bank1 and Bank2 remain reserved for runtime persistent data. An ELF
loader must use its actual load segments, not the alpha.30 segment list.

Final allocation: CODE free 1619 words, DATA free 957 words, CODE+DATA free 2576
words (gate 2048), DIAG free 3270 words, BOOT free 6 words. Total Bank0 free 5852
words. This relocates cold functions; total program usage grows by 308 words
relative to alpha.30. RAMM1 free 105 words; the stack remains 0x2D8 words.

Build all objects when changing HAL_ADCData_t. Candidate was built with TI C2000
CGT 25.11.1.LTS and `gmake -B -C HMC_BL5_V2_FLASH -j4`, followed by an incremental
rebuild for a diagnostic forward declaration. Global optimizer settings and
control/protection function options are unchanged.

`verify_hmc_builds.ps1 -FlashOnly` now passes `--flash-only` to the motor verifier.
All common source/model checks and the current BL5v2 map still run. One separate
legacy-map test is explicitly skipped because the other seven configurations
were not rebuilt. Default verification continues to require all eight maps.
`python tools/test_ibus_snapshot.py` compiles the actual HAL conversion, FAST
protection function, background commit block, and complete explicit-clear
function with host hardware stubs. It checks 74 assertions plus source lifetime
and ordering guards. This does not emulate TI FAST or establish hardware timing.

## Motor identification frequency

The SDK initialization sets `RoverL_excFreq_Hz` to 300 Hz and the R/L stage wait
to 5 seconds. These settings are independent of the motor configuration's
`max_freq_mhz` and `flux_exc_mhz` (10 Hz in the present 24 V bench plan). Alpha.31
does not clamp the R/L injection to 10 Hz or alter its duration. Electrical
injection frequency is not a measured shaft speed. The actual stage transition,
current, supply behavior, and scope waveform need another bounded hardware test.
