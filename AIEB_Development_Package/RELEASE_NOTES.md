# Release Notes: AIEB Development Package v1.1.0

**Tarih:** 2026-12-02 · **Arşiv:** `release/AIEB_Development_Package_v1.1.0.zip` · **Manifest:** `RELEASE_MANIFEST.json` · **Checksum'lar:** `SHA256SUMS`

## 1.1.0'daki yenilikler
- **Sade uygulama arayüzü `BFI_AIEB_HAL_*`** (`include/bfi_aieb_hal.h`): `Init(NULL)` kartı başlatır ve tüm kanalları açar. `A429_Send/Receive`, `RS422_Send/Printf/ReadLine`, `Timer*`, `Print*`, `Led`, `Halt` fonksiyonları ve `LastError` ile hata nedeni sağlanır.
- **Örnekler** yalnızca bu arayüzle yeniden yazıldı (30–60 satır); kartta otomatik kontrol ediliyorlar (TC-0430..0434).
- **Uyumluluk:** `aieb_hal_*` API'si değişmedi. FPGA tasarımı ve bitstream değişmedi (6B0EDA7A).
- Ayrıntı: `CHANGELOG.md`.

## Sürüm durumu
**1.1.0, hardware-verified (kısmi).**
- **Host tarafı:** host testleri, coverage, sanitizer, statik analiz, FPGA simülasyonu ve yeniden üretilebilirlik kontrolleri PASS.
- **Donanım:** HAL ve sade arayüz kart üzerinde test edildi (15 PASS, stres 100/100, Ballard 2/2, örnekler 5/5).
- **Açık kalan:** RS-422 dış hat testi (kablo gerekiyor) çalıştırılmadı.

**Production-ready ilan edilmez.** Kullanıma alınmadan önce:
- açık donanım doğrulamaları (bölüm "Açık donanım doğrulamaları") tamamlanmalı,
- IP core'un yayın izni netleştirilmeli.

## İçerik
- **HAL:**
  - sade uygulama arayüzü `BFI_AIEB_HAL` (`include/bfi_aieb_hal.h`, `src/simple/`),
  - AIEB HAL kütüphanesi ve SF2 port'u (`include/`, `src/`, `config/`),
  - 4 örnek uygulama ve bir echo varyantı.
- **FPGA:**
  - Libero Tcl projesi, HDL ve kullanıcı IP'si (`fpga/rtl/a429_ipcore`), pin map, register map,
  - **doğrulanmış baseline bitstream 6B0EDA7A** ve candidate 6B0EFDBE (fabric digest baseline ile aynı, karta yüklenmedi).
- **Testler:** host, regression, donanım ve Ballard testleri.
- **Dokümanlar ve raporlar:** dokümanlar (`docs/`), raporlar (`reports/`).

## Desteklenen donanım
- **Kart:** M2S090TS-EVAL-KIT (SmartFusion2 M2S090TS, 484 FBGA, -1) + AIEB.
  - P18 = 2-3, P19 = 2-3.
  - FPGA tasarımı: `aieb_top`.
- **Test cihazı:** Ballard USB 429 (UA1420); isteğe bağlı.

## Dependency inventory
| Bağımlılık | Sürüm | Lisans / koşul | Pakette mi | Edinme |
|---|---|---|---|---|
| Microchip SmartFusion2 platform (CMSIS, HAL, MSS GPIO/MMUART, CoreUARTapb sürücüsü, sys_config) | Libero 2025.2 export | "All rights reserved", redistribution koşulu belirtilmemiş | **Hayır** | `scripts/import_vendor_platform.py` (baseline'dan ya da Libero "Export Firmware" çıktısından) |
| CMSIS core (core_cm3.h) | V4.5 (SoftConsole) | Arm CMSIS lisansı (SoftConsole içinde) | Hayır | SoftConsole kurulumu |
| CUnit | 2.1-3 | LGPL-2.0 | Hayır | CMake indirir (SHA-256 sabit) ya da `.tools/cunit` |
| gcovr | 7.2 | BSD-3-Clause | Hayır | `pip install gcovr==7.2` (paket venv'i) |
| Libero SoC IP core'ları (MSS, CoreAPB3, COREAHBTOAPB3, CoreUARTapb, CORESPI, CoreResetP) | Libero 2025.2 vault | Microchip IP lisansı | Hayır (vault) | `fpga/scripts/fpga.py cores` |
| ARINC 429 IP core (`fpga/rtl/a429_ipcore`) | kullanıcı IP'si | sahibi kullanıcı; **public yayın izni henüz onaylanmadı** | Evet (yerel paket) | — |
| Ballard BTIDriver Python API | 1.0.1 | Astronics/Ballard | Hayır | Ballard USB5G API kurulumu |
| pyserial, PyYAML | 3.5 / 6.0 | BSD / MIT | Hayır | pip |
| tectonic / Doxygen / cppcheck | 0.15.0 / 1.12.0 / 2.16.0 | MIT / GPL-2.0 / GPL-3.0 (araç olarak kullanılır) | Hayır | portable indirme (`.tools/`) ya da sistem kurulumu |

Paket kendisi için yeni bir lisans tanımlamaz. Kaynak kod ve IP sahipliği mevcut sahiplerinde kalır.

## Doğrulama özeti
Ayrıntı: `FINAL_VERIFICATION_REPORT.md`, `reports/ci/ci_summary.md`, `docs/traceability/TRACEABILITY_MATRIX.md`.

| Doğrulama | Sonuç |
|---|---|
| Unit / integration / regression (GCC 8.5) | 102/102 PASS |
| Aynı testler, MSVC + AddressSanitizer | 102/102 PASS |
| Coverage | line %99.9, branch %96.6, function %100 |
| FPGA simülasyonu | 4/4 PASS |
| Donanım | 15 PASS, 1 NOT RUN; stres 1/1; Ballard 2/2; örnekler 5/5 |
| Analiz ve inspection | 12/12 PASS; MSVC `/analyze` + cppcheck 0 bulgu |
| Requirement'lar | 191 requirement: 187 VERIFIED, 3 PARTIAL, 1 NOT VERIFIED (FPGA-REQ-0024, RS-422 kablosu) |

## Açık donanım doğrulamaları
- **TC-0413 (RS-422 CH2↔CH3 dış loopback):** çapraz kablo takılıyken `hw_run.py --gdb-log --elf .../aieb_hw_test.elf` ile çalıştırılmalı.
- **HI-3593 hatlarının harici ARINC test cihazıyla HAL üzerinden testi:** baseline'da yapıldı, bu pakette yapılmadı (HI-3593 SELFTEST ile kart üzerinde doğrulandı).
- **Candidate bitstream 6B0EFDBE karta yüklenmedi:** fabric digest'i baseline ile aynı olsa da dosyanın kendisi test edilmedi.

## Bilinen kısıtlar
Bkz. `docs/DECISIONS.md` (Kısıtlar) ve `README.md`.
