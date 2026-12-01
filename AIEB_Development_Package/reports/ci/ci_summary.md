# CI summary

Date: 2026-12-02 00:22:05, duration 165 s

| Step | Status | Detail |
|---|---|---|
| regmap | PASS | Register map check: PASS (0 error(s)) |
| pins | PASS | Pin report check: 42 ports, 0 errors |
| timing | PASS | GL0 100 MHz, worst setup slack 3.702 ns, no violations (multi-corner max/min) |
| bitstream | PASS | sf2_aieb.stp SHA-256 d60cc2785a7d4de1..., signature 6B0EDA7A, M2S090TS 484 FBGA -1 |
| inspect_examples | PASS | examples use only public interfaces |
| inspect_simple | PASS | examples include only bfi_aieb_hal.h and call only BFI_AIEB_HAL_*; LED and halt behaviour present |
| inspect_regs | PASS | all IP core register accesses use AIEB_REG_READ32/WRITE32 |
| inspect_design | PASS | identifiers, SLP <= HS, device, console, GPIO safe states present |
| fpga_repro | PASS | candidate 6B0EFDBE: fabric digest and checksum BAB2 identical to baseline 6B0EDA7A, pin report identical, no timing violation |
| host | PASS | GCC 8.5.0: 100% tests passed, 0 tests failed out of 3 |
| coverage | PASS | line 99.9%, branch 96.6%, function 100.0% |
| sanitize | PASS | MSVC AddressSanitizer: 100% tests passed, 0 tests failed out of 3 (UBSan: not available on MSVC/MinGW) |
| target | PASS | built: 7 ELF files (reports/build/target_sizes.txt) |
| no_heap | PASS | no malloc/calloc/realloc/free/_sbrk reference in libaieb_hal.a, libbfi_aieb_hal.a, libaieb_port_sf2.a, libbfi_aieb_hal_sf2.a |
| warnings | PASS | warnings-as-errors builds: {'host': 'PASS', 'sanitize': 'PASS', 'target': 'PASS'} |
| static | PASS | MSVC /analyze, cppcheck: no finding |
| baseline | PASS | Baseline verification: 283/283 files unchanged -> PASS |
| sim | PASS | AIEB-TC-0503 tb_a429_apb: PASS (51 checks ok, 0 failed) |
| hw | PASS | hw_test rc=0, stress rc=0, ballard rc=0, examples rc=0 |
| trace | PASS | Traceability check: PASS (0 error(s)) |
