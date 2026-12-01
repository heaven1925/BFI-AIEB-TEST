# Changelog

Biçim: [Keep a Changelog](https://keepachangelog.com/), sürümleme: [Semantic Versioning](https://semver.org/).

## [1.1.0] - 2026-12-02

Sade uygulama arayüzü. FPGA tasarımı ve bitstream değişmedi (baseline 6B0EDA7A). `aieb_hal_*` API'si geriye uyumlu.

### Eklenenler
- **Sade uygulama arayüzü `BFI_AIEB_HAL_*`** (`include/bfi_aieb_hal.h`, `src/simple/`):
  - `Init(cfg | NULL)` tek çağrıyla platformu, console'u ve HAL'i başlatır, mevcut cihazların tüm ARINC 429 ve RS-422 kanallarını açar ve envanteri yazar.
  - ARINC 429: `A429_Send(tx, label, data)`, `A429_SendMsg`, `A429_Receive` (çözülmüş kelime: label, SDI, data, SSM, parity), `A429_Print`.
  - RS-422: `RS422_Send`, `RS422_Printf`, `RS422_ReadLine` (satır tamponlama).
  - Yardımcılar: `Print`, `TimerStart` / `TimerExpired`, `PrintInventory`, `PrintStatus`, `LastError`, `Led`, `LedToggle`, `Halt`.
  - CMake kütüphaneleri: `bfi_aieb_hal` (portable) ve `bfi_aieb_hal_sf2` (SF2 binding).
- **`console_vsnprintf`:** console formatter'ı ile buffer'a yazma.
- **Requirement'lar:** AIEB-SW-REQ-0160..0181 (sade arayüz ve console buffer formatter).
- **Testler:**
  - integration TC-0170..0183 (sade arayüz, cihaz modelleri üzerinde) ve unit TC-0084 (`console_vsnprintf`);
  - donanım TC-0430..0434: `tests/hardware/host/examples_check.py` örnekleri kartta çalıştırıp çıktılarını kontrol eder;
  - inceleme TC-0611: örnekler yalnızca `bfi_aieb_hal.h` kullanır.

### Değişenler
- **Örnekler sadeleşti:** dört örnek yalnızca sade arayüzle yeniden yazıldı (30–60 satır). `examples/common` kaldırıldı. `integrated` örneği LED 0'ı heartbeat olarak yakıp söndürür.
- **CI:**
  - `inspect` adımına `inspect_simple` eklendi;
  - coverage'a `src/simple` eklendi;
  - `static` ve `no_heap` adımları yeni kütüphaneleri de kapsıyor;
  - `hw` adımı örnek kontrolünü de çalıştırıyor.
- **Dokümanlar:** SDD'ye sade arayüz bölümü eklendi; CODING_STANDARD'a isimlendirme kuralı, DECISIONS'a D-17..D-19 eklendi; GUIDE bölüm 9, 11.0 ve 12 güncellendi.

## [1.0.0] - 2026-12-01

İlk sürüm. Donanımda doğrulanmış BFI-AIEB-SF2-TEST projesinden (baseline, FPGA signature 6B0EDA7A) türetildi.

### Eklenenler

**HAL ve sürücüler**
- **AIEB HAL** (`AIEB_HAL_*`):
  - ortak ARINC 429 arayüzü (SPI/HI-3593 ve PL/IP core backend'leri, strategy),
  - RS-422 modülü,
  - status kodları ve sürüm,
  - platform port arayüzü (dependency inversion).
- **Register map tek kaynak:** `fpga/regmap/aieb_fpga_regmap.yaml` → `config/generated/aieb_fpga_map.h` ve HSI tabloları; VHDL ve Libero Tcl'e karşı otomatik kontrol (`scripts/gen_regmap.py`).
- **Board konfigürasyonu tek başlıkta:** `config/aieb_board_sf2.h`.

**Testler**
- **Host test altyapısı:**
  - CUnit 2.1-3 runner (JUnit XML),
  - cihaz modelleri (HI-3593 SPI protokolü, IP core register davranışı),
  - mock pin/serial, deterministik zaman stub'ı.
- **Test setleri:** 33 unit, 46 integration ve 8 regression testi. Regression testleri baseline kaynaklarından üretilen golden trace'lerle karşılaştırır.
- **Donanım testleri:**
  - `aieb_hw_test` (TC-0400..0415), stres varyantı (TC-0416),
  - Ballard harici hat testi (TC-0420/0421),
  - `scripts/hw_run.py` (seri port ya da GDB ile RAM'den rapor okuma).

**Örnekler:** `spi_a429`, `pl_a429` (+ echo varyantı), `rs422`, `integrated`.

**Build, CI ve FPGA**
- **Build ve CI:**
  - CMake + CTest, `CMakePresets.json` (host-gcc, host-gcc-coverage, host-msvc-asan, target-sf2),
  - `scripts/ci.py` (17 adım),
  - coverage (gcovr), MSVC ASan, MSVC `/analyze`.
- **FPGA:** `fpga/scripts/fpga.py` (batch Libero), `fpga/sim/run_sim.py` (QuestaSim), candidate bitstream versiyonlama ve baseline ile yeniden üretilebilirlik kontrolü.

**Dokümantasyon ve süreç**
- **Requirements (YAML, tek kaynak):** 99 SW, 31 FPGA, 12 IF, 27 LLR; ayrıca doğrulama aktiviteleri.
- **LaTeX dokümanlar:** SRS, FRS, HSI, SDD, STS, TRACE.
- **Traceability:** `scripts/trace.py`; matris CSV, MD, JSON ve PDF olarak.
- **Diğer:** baseline snapshot ve manifest, karar kaydı, kodlama standardı, README, GUIDE, release script'i.

### Değişenler (baseline'a göre)
- **SPI `tx_open` (D-06):** TCR'yi soft reset olmadan yazıyor; hız, parity ve SELFTEST TCR shadow ile bağımsız.
- **IP core sürücüsü (D-02):** register adlarını üretilen map'ten alıyor; erişim dizileri değişmedi (regression ile kanıtlı).
- **Libero Tcl yolları:** paket klasör yapısına uyarlandı (`fpga/rtl`, `fpga/constraints`). Üretilen fabric bitstream'i baseline ile bit düzeyinde aynı.

### Düzeltilenler
- **`io_delay_ms` (D-04):** en fazla 1 ms erken dönebiliyordu; artık en az istenen süre kadar bekliyor. Donanım stres testinde bulundu.
- **ARINC 429 front end (D-05):** belirsiz değerlendirme sırası (`backend(dev, &d)->f(d, ...)`) giderildi. MSVC build'inde bulundu.

### Kaldırılanlar
- Hiç kullanılmayan bir status eşleme fonksiyonu (dead code, coverage analizinde bulundu).
