# AIEB Software & FPGA Development Package

**Sürüm 1.1.0**: SmartFusion2 (M2S090TS) üzerinde AIEB (Avionics Interface Extension Board) arayüzlerini kullanmak için HAL kütüphanesi, FPGA tasarımı, testler ve dokümantasyon.

## Genel bakış
Paket, donanımda doğrulanmış BFI-AIEB-SF2-TEST projesinden türetilmiştir (baseline, bkz. [BASELINE.md](BASELINE.md)). İçeriği:

- **Sade uygulama arayüzü `BFI_AIEB_HAL_*`** (`include/bfi_aieb_hal.h`): tek `Init` çağrısı ve `bool` dönen birkaç fonksiyon. Uygulama kodu kanal konfigürasyonu, kelime formatı ve parity ile uğraşmaz.
- **AIEB HAL** (`include/`, `src/`): ARINC 429 (SPI ve PL backend'leri tek arayüzde) ve RS-422 için tam özellikli C11 kütüphanesi. Heap kullanmaz, warning'siz derlenir, host'ta test edilebilir.
- **FPGA** (`fpga/`): Libero SoC Tcl projesi, HDL, pin map, register map (tek kaynak), doğrulanmış baseline bitstream ve yeniden üretilen candidate'ler.
- **Testler** (`tests/`): CUnit unit, integration ve regression testleri (baseline'a karşı); cihaz modelleri; donanım testleri ve Ballard host testi.
- **Dokümanlar** (`docs/`): SRS, FRS, HSI, SDD, STS (LaTeX), traceability matrisi, karar kaydı, kodlama standardı.
- **Otomasyon** (`scripts/`): tek komutla CI, coverage, statik analiz, traceability, doküman ve release üretimi.

## Desteklenen donanım ve arayüzler

| Donanım | |
|---|---|
| Kart | M2S090TS-EVAL-KIT (SmartFusion2 M2S090TS, 484 FBGA) + AIEB (P18 = 2-3, P19 = 2-3) |
| FPGA tasarımı | `aieb_top`, baseline bitstream signature **6B0EDA7A** |

| Arayüz | HAL kanalları | Donanım |
|---|---|---|
| SPI ARINC 429 | `AIEB_A429_TX_SPI1..3`, `AIEB_A429_RX_SPI1_1..SPI3_2` | 3 × Holt HI-3593 (CORESPI, 1.5625 MHz) |
| PL ARINC 429 | `AIEB_A429_TX_PL1..2`, `AIEB_A429_RX_PL1..2` | FPGA ARINC 429 IP core + HI-8596 / HI-8591 |
| RS-422 | `AIEB_RS422_CH2`, `AIEB_RS422_CH3` | 2 × CoreUARTapb + SN65HVD33 |

## Mimari
```
Uygulama (examples/)  ->  sade arayüz BFI_AIEB_HAL (src/simple)  ->  AIEB HAL (src/hal)  ->  sürücüler (src/drivers)
     -> port arayüzü (include/aieb_hal_port.h, include/io)  ->  SF2 port (src/port/sf2)
     -> Microchip platformu (third_party/microchip, pakete dahil değil)  ->  donanım
```
Ayrıntılar: [docs/design/AIEB-SDD.tex](docs/design/AIEB-SDD.tex).

## Hızlı başlangıç
Komutlar paket kökünde çalıştırılır.
```
python scripts/import_vendor_platform.py --from-baseline ../BFI-AIEB-SF2-TEST   # target build için bir kez
python scripts/ci.py                                                            # build, test, coverage, analiz, traceability
```
Bir uygulamanın tamamı:
```c
#include "bfi_aieb_hal.h"

int main(void)
{
    BFI_A429_Msg msg;

    if (!BFI_AIEB_HAL_Init(NULL)) { BFI_AIEB_HAL_Halt("init failed"); }   /* tüm kanallar açılır */
    BFI_AIEB_HAL_A429_Send(BFI_A429_TX_PL1, 0310u, 1234u);
    for (;;) {
        if (BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_PL1, &msg)) { BFI_AIEB_HAL_A429_Print("RX", &msg); }
    }
}
```
Kart üzerinde test (FlashPro5 boşta olmalı):
```
python scripts/hw_run.py --gdb-log --elf build/target-sf2/tests/hardware/aieb_hw_test.elf --results reports/hardware/aieb_hw_test.json
```
Kurulum, build, örnekler, FPGA ve sorun giderme: **[GUIDE.md](GUIDE.md)**.

## Gereksinimler
- **Python:** 3.10+ ve PyYAML; donanım testleri için pyserial.
- **Build araçları:** CMake ≥ 3.21 ve Ninja; host GCC (coverage için gcov ile).
- **Target:** SoftConsole v2021.1 (arm-none-eabi-gcc 9.2.1, OpenOCD).
- **İsteğe bağlı:** Libero SoC 2025.2 (FPGA build ve simülasyonu), MSVC (ASan, `/analyze`), gcovr 7.2, LaTeX motoru (tectonic veya TeX Live), Doxygen, cppcheck, Ballard BTIDriver.

## Doğrulama durumu (02.12.2026, sürüm 1.1.0)

| Alan | Sonuç |
|---|---|
| Host testleri (GCC ve MSVC+ASan) | 34 unit + 60 integration + 8 regression: **PASS** |
| Regression | Baseline sürücü kaynaklarıyla birebir aynı SPI ve register dizileri |
| Coverage (üretim kaynakları, sade arayüz dahil) | line %99.9, branch %96.6, function %100 |
| FPGA simülasyonu (QuestaSim) | 4/4 testbench **PASS** |
| Donanım (kart + AIEB) | 15 PASS, 1 NOT RUN (RS-422 çapraz kablo yok); stres 100/100; Ballard harici hat testi 2/2 **PASS**; örnekler 5/5 **PASS** |
| FPGA yeniden üretimi | Candidate 6B0EFDBE'nin fabric digest'i baseline 6B0EDA7A ile **aynı** |
| Statik analiz | MSVC `/analyze` + cppcheck 2.16: 0 bulgu (`reports/static/STATIC_ANALYSIS_REPORT.md`) |
| Traceability | 191 requirement, 142 doğrulama aktivitesi; 187 VERIFIED, 3 PARTIAL, 1 NOT VERIFIED |

Ayrıntı: [FINAL_VERIFICATION_REPORT.md](FINAL_VERIFICATION_REPORT.md), [docs/traceability/TRACEABILITY_MATRIX.md](docs/traceability/TRACEABILITY_MATRIX.md).

## Bilinen kısıtlar
- RS-422 dış hat testi (AIEB-TC-0413) kablo gerektirir; bu sürümde çalıştırılmadı.
- Candidate bitstream'ler karta programlanmadı; doğrulanmış bitstream baseline 6B0EDA7A'dır.
- Microchip platform dosyaları pakete dahil değildir (redistribution koşulları belirtilmemiş); script ile import edilir.

Tam liste: [docs/DECISIONS.md](docs/DECISIONS.md).

## Dokümanlar
| Doküman | Dosya |
|---|---|
| Software Requirements Specification | `docs/requirements/AIEB-SRS.tex` (PDF: `docs/pdf/AIEB-SRS.pdf`) |
| FPGA Functional Requirements Specification | `docs/requirements/AIEB-FRS.tex` |
| Hardware-Software Interface Specification | `docs/requirements/AIEB-HSI.tex` |
| Software Design Description | `docs/design/AIEB-SDD.tex` |
| Software Test Specification | `docs/verification/AIEB-STS.tex` |
| Traceability Matrix | `docs/traceability/TRACEABILITY_MATRIX.{csv,md,pdf}` |
| Requirement kaynağı | `requirements/*.yaml` |
| API dokümanı | `docs/api/html/index.html` (Doxygen; `docs/api/Doxyfile`) |
| Sürüm notları | [CHANGELOG.md](CHANGELOG.md), [RELEASE_NOTES.md](RELEASE_NOTES.md), `RELEASE_MANIFEST.json` |
