# Final Verification Report: AIEB Development Package v1.1.0

**Tarih:** 2026-12-02 (1.0.0: 2026-12-01) · **Ortam:**
- Windows 10, Python 3.14.3,
- GCC 8.5.0 (MinGW), MSVC 14.50, arm-none-eabi-gcc 9.2.1,
- CMake 4.2.3 + Ninja 1.12.1, Libero SoC 2025.2 + QuestaSim,
- M2S090TS-EVAL-KIT + AIEB, Ballard UA1420.

Durum değerleri: **PASS**, **FAIL**, **NOT RUN** (ön koşul yok, ör. kablo ya da araç onayı), **BLOCKED**, **NOT APPLICABLE**. Her sonuç bir kanıt dosyasına bağlıdır.

## 1. Implementation özeti

### 1.1.0'da yapılanlar
1. **Sade uygulama arayüzü `BFI_AIEB_HAL_*`:**
   - portable kısım: `src/simple/bfi_aieb_hal.c`, host'ta test edilir;
   - SF2 binding: `src/simple/bfi_aieb_hal_sf2.c`, platform, console RAM log, LED ve Halt;
   - yardımcı: `console_vsnprintf`.
2. **Örnekler:** dördü yalnızca sade arayüzle yeniden yazıldı (toplam 181 satır); `examples/common` kaldırıldı.
3. **Requirement'lar:** AIEB-SW-REQ-0160..0181 (22 yeni).
4. **Testler:**
   - integration TC-0170..0183 ve unit TC-0084;
   - donanım TC-0430..0434 (`tests/hardware/host/examples_check.py`);
   - inceleme TC-0611.
5. **CI ve araçlar:**
   - `inspect_simple` eklendi; coverage, static ve no_heap yeni kaynakları kapsıyor; `hw` adımı örnek kontrolünü çalıştırıyor;
   - `trace.py` sonuç dosyalarını verification.yaml'dan okuyor (önceden sabit liste).
6. **Dokümanlar:** SDD, CODING_STANDARD, DECISIONS (D-17..D-19), GUIDE, README, CHANGELOG, RELEASE_NOTES.
7. **Değişmeyenler:** FPGA tasarımı ve bitstream. Karttaki tasarım salt okunur kontrol edildi: `aieb_top`, 6B0EDA7A, BAB2.

### 1.0.0'da yapılanlar
1. **Baseline:**
   - BFI-AIEB-SF2-TEST'in snapshot'ı ve 283 dosyalık SHA-256 manifest'i alındı,
   - baseline ağacına hiç yazılmadı (doğrulama PASS).
2. **Analiz:** repository analiz raporu yazıldı (`docs/REPOSITORY_ANALYSIS.md`).
3. **Paket mimarisi:**
   - katmanlar: uygulama → HAL → sürücüler → port arayüzü → SF2 port → vendor,
   - public ve private arayüzler ayrıldı.
4. **Register map:** tek kaynak (YAML); C header ve HSI tabloları buradan üretiliyor; VHDL ve Libero Tcl'e karşı otomatik kontrol ediliyor.
5. **AIEB HAL:**
   - `AIEB_HAL`, `AIEB_HAL_ARINC429` (SPI ve PL backend'leri), `AIEB_HAL_RS422`, `AIEB_HAL_Port`,
   - board konfigürasyonu tek başlıkta,
   - SF2 port'u (composition root ve kesme yönlendirmesi).
6. **Test altyapısı:**
   - CUnit runner (JUnit XML), cihaz modelleri (HI-3593, IP core), mock ve stub'lar,
   - 33 unit, 46 integration, 8 regression testi.
7. **Regression:** baseline'ın doğrulanmış sürücü kaynaklarından golden trace üretimi ve birebir karşılaştırma.
8. **Donanım:**
   - HW test uygulaması (16 case) ve stres varyantı,
   - Ballard harici hat testi,
   - `hw_run.py` (seri port ya da GDB ile RAM'den rapor).
9. **Örnekler:** 4 örnek ve echo varyantı; kartta çalıştırıldı, çıktıları kaydedildi.
10. **FPGA:**
    - Python batch araçları (`fpga.py`, `run_sim.py`),
    - paket script'leriyle candidate bitstream üretildi; fabric digest'i baseline ile aynı.
11. **Requirements ve dokümanlar:**
    - requirement'lar YAML'de tek kaynak,
    - LaTeX SRS, FRS, HSI, SDD, STS, TRACE,
    - traceability aracı ve matris.
12. **CI ve release:**
    - `ci.py` (19 adım), coverage, ASan, statik analiz (MSVC `/analyze` + cppcheck), CMake preset'leri,
    - release ve taşınabilirlik script'i.
13. **Dokümanlar:** README, GUIDE, CHANGELOG, RELEASE_NOTES, DECISIONS, CODING_STANDARD, BASELINE.

### Oluşturulan / değiştirilen dosyalar
| Kategori | Durum | Dosyalar |
|---|---|---|
| Yeni (paket kodu) | oluşturuldu | `include/aieb_hal*.h`, `src/hal/*`, `src/drivers/aieb_reg.h`, `src/port/sf2/aieb_port_sf2.*`, `src/util/console/console_tee.*`, `config/*`, `examples/**`, `tests/**`, `scripts/*.py`, `fpga/scripts/fpga.py`, `fpga/sim/run_sim.py`, `fpga/regmap/*.yaml`, `requirements/*.yaml`, `docs/**`, `cmake/*`, `CMakeLists.txt`, `CMakePresets.json` |
| Baseline'dan alınan, davranışı korunan | taşındı | `src/drivers/{hi3593,a429ip,a429,ringbuf,io}`, `src/port/sf2/sf2_*`, `src/util/console/console.c`, `tests/hardware/testkit`, `tools/ballard/{a429,ballard}.py`, `fpga/project/*.tcl`, `fpga/rtl/**`, `fpga/constraints/*.csv`, `fpga/scripts/check_pins.py` |
| Baseline'dan alınıp değiştirilen | değişti | `a429ip.c/.h` (üretilen register adları, erişim seam'i), `a429_word.c` (include), `sf2_time.c` (`io_delay_ms` düzeltmesi), `sf2_gpio.c`, `sf2_time.c`, `aieb_port_sf2.c` (ISR prototipleri), sürücülerdeki `@requirement` yorumları, Libero Tcl'deki yollar ve yorumlar |

### Mimari ve refactoring kararları
`docs/DECISIONS.md` (D-01..D-15) ve AIEB-SDD bölüm 6. Özet:
- **Facade + strategy:** iki ARINC 429 backend'i tek arayüzde; farklar capability olarak raporlanıyor.
- **Dependency inversion:** port arayüzü.
- **Tek kaynak:** register map (YAML) ve pin map (CSV).
- **Test seam'i:** üretim kodu değişmeden test için register erişim seam'i.

### Baseline ile farklar
Regression testleri, baseline sürücülerinin ve paketin cihaz erişim dizilerinin aynı olduğunu gösteriyor (TC-0300..0307). Bilinçli farklar:

| ID | Fark | Kanıt |
|---|---|---|
| D-04 | `io_delay_ms` düzeltmesi | TC-0415, TC-0416 |
| D-05 | değerlendirme sırası hatası düzeltildi | — |
| D-06 | SPI `tx_open` TCR'yi soft reset olmadan yazıyor | TC-0401..0405 |
| — | HAL katmanının kendisi (yeni) | — |

## 2. Requirements özeti
| Doküman | Sayı |
|---|---|
| Software (AIEB-SRS, `AIEB-SW-REQ-*`) | 121 |
| FPGA (AIEB-FRS, `AIEB-FPGA-REQ-*`) | 31 |
| Interface (AIEB-HSI, `AIEB-IF-REQ-*`) | 12 |
| Low-level (AIEB-SDD, `AIEB-LLR-*`) | 27 |
| **Toplam** | **191** |
| Doğrulama aktivitesi olan | 191 (%100) |
| VERIFIED (tüm aktiviteler PASS) | 187 |
| VERIFIED (PARTIAL), en az bir PASS ve bir NOT RUN | 3: AIEB-SW-REQ-0107, -0109, AIEB-IF-REQ-0009 |
| NOT VERIFIED | 1: AIEB-FPGA-REQ-0024 (RS-422 RX kesmesi; kablo gerekiyor, TC-0413 NOT RUN) |

Köken dağılımı:
- **RE:** doğrulanmış baseline'dan reverse-engineering,
- **EXT:** dış doküman,
- **DES:** paket tasarım kararı.

Her requirement'ın kökeni YAML'de ve SRS/FRS/HSI tablolarında yazılı.

## 3. Verification özeti
| Seviye | Sayı | PASS | FAIL | NOT RUN | Kanıt |
|---|---|---|---|---|---|
| Unit (host) | 34 | 34 | 0 | 0 | `reports/tests/aieb_unit_tests.xml` |
| Software integration (host) | 60 | 60 | 0 | 0 | `reports/tests/aieb_integration_tests.xml` |
| Regression (baseline golden) | 8 | 8 | 0 | 0 | `reports/tests/aieb_regression_tests.xml` |
| FPGA simulation | 4 | 4 | 0 | 0 | `reports/fpga_sim/results.json` (107 kontrol) |
| Hardware integration | 16 | 16 | 0 | 0 | `reports/hardware/aieb_hw_test.json`, `aieb_hw_stress.json` |
| Hardware functional | 8 | 7 | 0 | 1 | `reports/hardware/ballard_pl_echo.json`, `examples.json`; TC-0413 NOT RUN (RS-422 kablosu yok) |
| Analysis | 8 | 8 | 0 | 0 | `reports/ci/checks.json` |
| Inspection | 4 | 4 | 0 | 0 | `reports/ci/checks.json` |
| **Toplam** | **142** | **141** | **0** | **1** | `docs/traceability/TRACEABILITY_MATRIX.*` |

- **Donanım bağımlı test:** 24 (16 HW integration + 8 HW functional). Hepsi bu çalışmada paketin kendi binary'leriyle kartta çalıştırıldı, yalnızca TC-0413 çalıştırılamadı.
- **BLOCKED:** 0. **NOT APPLICABLE:** 0.

**Aynı host testleri MSVC 14.50 + AddressSanitizer ile:** 102/102 PASS, bellek hatası yok. UBSan bu derleyicilerde yok: NOT APPLICABLE.

**Requirement coverage:** doğrulama aktivitesi ataması %100 (191/191). En az bir PASS ile doğrulanan: %99.5 (190/191).

**Structural code coverage** (gcovr 7.2; `src/hal`, `src/drivers`, `src/util`, `src/simple`; `reports/coverage/`):

| Metrik | Sonuç | Hedef | Durum |
|---|---|---|---|
| Line | %99.9 (1329/1330) | ≥ %90 | PASS |
| Branch | %96.6 (707/732) | ≥ %85 | PASS |
| Function | %100 (199/199) | ≥ %95 | PASS |
| Public API test kapsamı | tüm public fonksiyonlar integration testlerinde çağrılıyor | %100 | PASS |

Kalan boşluklar:
- **`a429ip_rxq.c:30`:** STAT.COUNT okunduktan sonra FIFO'nun boş çıkması durumundaki savunma `break`'i. Donanım ve model sayaç azalmadan bunu üretmez.
- **`hi3593.c`:** `hi3593_configure` içindeki read-back koşullarının bazı kısa devre kombinasyonları.
- **`bfi_aieb_hal.c`:** satırların %100'ü çalıştı. Kalan branch'ler, cihaz modellerinde aynı anda oluşturulamayan hata kombinasyonları (ör. açılış sırasında hem cihaz yokluğu hem bus hatası).

Coverage'ı yükseltmek için anlamsız test yazılmadı; exclusion yalnızca `--exclude-unreachable-branches` ile.

**Exclusion politikası (gerekçeli):**
- test, mock ve stub kodu: üretim kodu değil;
- CUnit ve vendor kodu: üçüncü taraf;
- `src/port/sf2` ve `src/simple/bfi_aieb_hal_sf2.c`: host'ta derlenemez (vendor header'ları, inline assembly); donanım testleriyle (TC-0434) ve inceleme ile (TC-0611) doğrulanır.

**Statik analiz ve derleyici kontrolleri:**

| Kontrol | Kapsam | Sonuç |
|---|---|---|
| GCC 8.5 strict warning'ler + `-Werror` | `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Wstrict-prototypes -Wmissing-prototypes -Wcast-qual -Wundef -Wswitch-enum -Wformat=2 -Wnull-dereference` | PASS, 0 warning |
| arm-none-eabi-gcc 9.2.1, aynı warning seti + `-Werror` | HAL, port, örnekler | PASS, 0 warning |
| MSVC `/W4 /WX` | HAL ve sürücüler | PASS; ilk çalıştırmada bir **gerçek hata** buldu (D-05), düzeltildi |
| MSVC `/analyze` | `src/hal`, `src/drivers`, `src/util`, `src/simple/bfi_aieb_hal.c` | PASS, 0 bulgu (`reports/static/msvc_analyze.txt`) |
| cppcheck 2.16 (exhaustive) | tüm üretim kodu, SF2 port dahil | PASS, 0 bulgu. Bir geçerli bulgu düzeltildi, üç false positive gerekçeli inline suppression ile kapatıldı: `reports/static/STATIC_ANALYSIS_REPORT.md` |
| Dinamik bellek yok | `libaieb_hal.a`, `libbfi_aieb_hal.a`, `libaieb_port_sf2.a`, `libbfi_aieb_hal_sf2.a` | PASS |
| Vendor kodu warning'leri | `aieb_platform_sf2` | ayrı derlenir, raporlanmaz (üçüncü taraf) |

**Diğer önemli doğrulamalar:**
| Doğrulama | Sonuç |
|---|---|
| Regression | 8 senaryo baseline ile birebir aynı (GCC ve MSVC) |
| FPGA yeniden üretimi | candidate 6B0EFDBE fabric digest `2516b9f6…` = baseline 6B0EDA7A; checksum BAB2; GL0 setup/hold slack +3.702 / +0.297 ns (ikisinde aynı); pin raporu ve sys_config aynı |
| Baseline bütünlüğü | 283/283 dosya değişmemiş |
| Taşınabilirlik | release arşivi başka dizine açıldı; build, test ve kontroller orada çalıştırıldı: bkz. `reports/release/portability.json` |
| Donanım stres testi | 100 iterasyon PASS (önce bulunan aralıklı hata D-04 ile giderildi) |
| Örnekler kartta (1.1.0) | spi_a429: 16/16 kelime + complement; pl_a429: 39/39 kelime/kanal; integrated: sent = forwarded = arrived = 70; rs422: iki kanal açık; hepsinde sürüm 1.1.0, 4/4 cihaz (`reports/hardware/examples.json`) |
| Tüketici proje | `BFI-AIEB-EXAMPLE` 0.2.0 paketin sade arayüzüyle derlendi (0 warning) ve kartta çalıştı |

## 4. Release özeti
| Öğe | Değer |
|---|---|
| Paket sürümü | 1.1.0 (SemVer) |
| Paket konumu | `BFI-AIEB-TestWS/AIEB_Development_Package/` |
| Release arşivi | `release/AIEB_Development_Package_v1.1.0.zip` (+ `.sha256`) |
| Bitstream | doğrulanmış: `fpga/bitstream/baseline/6B0EDA7A/`; candidate: `fpga/bitstream/candidates/6B0EFDBE/` (not hardware verified) |
| Kütüphane | `include/`, `src/`, `config/` |
| Dokümanlar | `docs/` (LaTeX kaynakları; PDF: `docs/pdf/` SRS 15, FRS 8, HSI 8, SDD 12, STS 39, TRACE 14 sayfa), API dokümanı `docs/api/html` (Doxygen, 0 uyarı), `README.md`, `GUIDE.md` |
| Test raporları | `reports/` (tests, coverage, ci, hardware, fpga_sim, static, release) |
| Manifest ve checksum'lar | `RELEASE_MANIFEST.json`, `SHA256SUMS` |

**Build komutları:**
- `python scripts/ci.py`
- `cmake --preset host-gcc && cmake --build --preset host-gcc && ctest --preset host-gcc`
- `cmake --preset target-sf2 && cmake --build --preset target-sf2`

**Bilinen kısıtlar:** `docs/DECISIONS.md` ve `RELEASE_NOTES.md`.

## 5. Açık konular
| Tür | Konu | Öneri |
|---|---|---|
| Donanım doğrulaması | TC-0413 RS-422 CH2↔CH3 dış loopback (AIEB-FPGA-REQ-0024) | çapraz kablo takılı iken `python scripts/ci.py --steps target --with-hw` |
| Donanım doğrulaması | candidate bitstream 6B0EFDBE karta programlanmadı | gerekiyorsa programla, ardından `--with-hw` ile regression |
| Tamamlandı (kullanıcı onayı sonrası) | tectonic ile 6/6 PDF, Doxygen HTML (0 uyarı), cppcheck (0 bulgu) üretildi | — |
| Doğrulanmamış varsayım | Linux üzerinde build ve script'ler | bir Linux CI runner'ında `python scripts/ci.py` |
| Doğrulanmamış varsayım | SoftConsole'da ELF import ile debug akışı; `hw_run.py` seri port modu (COM19 meşguldü) | port boşken bir kez çalıştırılmalı |
| Lisans / yayın | `fpga/rtl/a429_ipcore` (kullanıcı IP'si) public repoya konabilir mi henüz onaylanmadı; Microchip platform dosyalarının redistribution koşulları belirsiz (pakete dahil edilmedi) | IP sahibinin kararı |
| Kapsam dışı | HI-3593 label memory ve priority register'ları; MSS SPI yolu; HI-3593 hatlarının bu paket üzerinden harici test cihazıyla testi (baseline'da yapılmıştı) | ihtiyaç olursa sonraki sürüm |

**Önerilen sonraki adımlar:**
1. RS-422 kablosuyla TC-0413;
2. paketin bağımsız bir git deposuna alınması ve `ci.py`'nin bir CI servisine bağlanması;
3. gerekirse candidate bitstream'in donanım regression'ı.
