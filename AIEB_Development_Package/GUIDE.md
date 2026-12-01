# AIEB Development Package: Kullanım Kılavuzu

Bu kılavuz, paketi ilk kez kullanan bir geliştiricinin kurulumdan donanım testine kadar her adımı yapabilmesi için yazıldı.

- **Çalışma dizini:** aksi belirtilmedikçe tüm komutlar **paket kökünde** (`AIEB_Development_Package/`) çalıştırılır.
- **Doğrulama durumu:** her komut grubunun yanında bu ortamda (Windows 10, Python 3.14) **doğrulandı** ya da **doğrulanmadı** yazar (1.0.0: 01.12.2026, 1.1.0: 02.12.2026).
- **Uygulama yazmak için en kısa yol:** bölüm 11.0, sade arayüz `BFI_AIEB_HAL_*`.

## İçindekiler
1. Paket yapısı ve kurulum
2. Gerekli yazılımlar ve toolchain
3. Vendor platform dosyalarının import edilmesi
4. Build: host ve target
5. Testler: unit, integration, regression, coverage, sanitizer, statik analiz
6. CI: tek komut
7. FPGA: Libero projesi, build, bitstream seçimi, programlama, simülasyon
8. Donanım: kart hazırlığı, uygulama yükleme, donanım testleri, Ballard testi, debug
9. Kütüphaneyi kendi projene entegre etmek
10. Donanım konfigürasyonu
11. API kullanımı: sade arayüz (BFI_AIEB_HAL), SPI ARINC 429, PL ARINC 429, RS-422, hata yönetimi, loopback
12. Örnek uygulamalar ve beklenen çıktılar
13. Doküman üretimi (LaTeX/PDF, Doxygen)
14. Traceability
15. Release paketi
16. Sorun giderme
17. Komutların doğrulama durumu

---

## 1. Paket yapısı ve kurulum

```
AIEB_Development_Package/
├── include/           public API (aieb_hal*.h, aieb_a429_word.h, io/*.h)
├── src/               hal/ (HAL), drivers/ (sürücüler), port/sf2/ (SmartFusion2), util/console
├── config/            aieb_hal_config.h, aieb_board_sf2.h, generated/aieb_fpga_map.h
├── fpga/              project/ (Libero Tcl), rtl/, constraints/, regmap/, sim/, scripts/, bitstream/
├── examples/          spi_a429, pl_a429, rs422, integrated (+ common)
├── tests/             unit/, integration/, regression/, mocks/, stubs/, hardware/
├── requirements/      software/fpga/interface/llr/verification .yaml (tek kaynak)
├── docs/              requirements/, design/, verification/, traceability/, api/, baseline/
├── scripts/           ci.py, trace.py, gen_docs.py, gen_regmap.py, hw_run.py, make_release.py ...
├── tools/ballard/     Ballard BTIDriver yardımcıları (Python)
├── cmake/             toolchain ve CUnit modülleri
├── reports/           test, coverage, analiz, donanım sonuçları
└── release/           release arşivi
```

**Kurulum:** paket kendi başına bir klasördür. Klasörü (ya da `release/AIEB_Development_Package_v1.0.0.zip` arşivini açarak) istediğin yere kopyala. Script'ler yalnızca göreli yollar kullanır.

## 2. Gerekli yazılımlar ve toolchain

| Yazılım | Sürüm (doğrulandı) | Kullanım | Zorunlu mu |
|---|---|---|---|
| Python | 3.14.3 (≥ 3.10) + PyYAML | tüm script'ler | evet |
| CMake / Ninja | 4.2.3 / 1.12.1 (VS Build Tools ile gelir) | build | evet |
| Host GCC + gcov | 8.5.0 (Libero SmartHLS içindeki MinGW-w64) | host testleri, coverage | host testleri için |
| MSVC | 14.50 (Visual Studio 2026 Build Tools) | ASan build, `/analyze` | isteğe bağlı |
| SoftConsole | v2021.1 (arm-none-eabi-gcc 9.2.1, OpenOCD, GDB) | target build, yükleme | target için |
| Libero SoC | 2025.2 (+ QuestaSim Pro), lisans `LM_LICENSE_FILE` | FPGA build ve simülasyon | FPGA için |
| gcovr | **7.2** (8.8 Python 3.14'te çalışmıyor) | coverage raporları | coverage için |
| CUnit | 2.1-3 (kaynak; build sırasında derlenir) | host testleri | otomatik |
| pyserial | 3.5 | `hw_run.py` (konsol modu) | donanım için |
| Ballard BTIDriver | 1.0.1 (USB5G API wheel) | Ballard testi | isteğe bağlı |
| tectonic veya TeX Live | 0.15.0 / herhangi | PDF | isteğe bağlı |
| Doxygen | 1.12.0 | API dokümanı | isteğe bağlı |
| cppcheck | 2.16.0 | statik analiz | isteğe bağlı |

**Araçların bulunması:** `scripts/aieb_tools.py` araçları şu sırayla arar:
1. ortam değişkeni,
2. paket içindeki `.tools/`,
3. `PATH`,
4. üreticinin standart kurulum yeri.

| Değişken | Anlamı |
|---|---|
| `SC_INSTALL_DIR` | SoftConsole kökü (varsayılan `C:\Microchip\SoftConsole-v2021.1`) |
| `AIEB_HOST_GCC_DIR` | host `gcc` / `gcov` klasörü |
| `LIBERO_INSTALL_DIR` | `...\Libero_SoC_2025.2\Libero_SoC` |
| `LM_LICENSE_FILE` | Libero / QuestaSim lisansı (Windows'ta kullanıcı ortamından da okunur) |
| `AIEB_TECTONIC`, `AIEB_DOXYGEN`, `AIEB_CPPCHECK`, `AIEB_GCOVR` | isteğe bağlı araçların yolları |
| `AIEB_QUESTA_BIN` | QuestaSim `win64` klasörü |

**gcovr kurulumu** (pakete özel venv, sistem Python'una dokunmaz). **Doğrulandı.**
```
python -m venv .tools/venv
.tools/venv/Scripts/python -m pip install gcovr==7.2      # Linux: .tools/venv/bin/python
```

**CUnit:** CMake, `.tools/cunit/CUnit-2.1-3` yoksa kaynak arşivini SourceForge'dan SHA-256 doğrulamasıyla indirir. Çevrimdışı kullanım için arşivi açıp `-DAIEB_CUNIT_SOURCE_DIR=<dizin>` ver.

**Linux:** host build ve testler için gcc, cmake, ninja ve python3 yeterli. SoftConsole ve Libero'nun Linux sürümleri de `SC_INSTALL_DIR` / `LIBERO_INSTALL_DIR` ile kullanılabilir. **Linux'ta doğrulanmadı** (bu çalışmada Linux makine yoktu).

## 3. Vendor platform dosyalarının import edilmesi

Microchip CMSIS, HAL, MSS sürücüleri ve Libero'nun ürettiği `sys_config` dosyalarının redistribution koşulları belirtilmediği için pakete dahil edilmedi. Target build'den önce **bir kez** import edilmeleri gerekir. **Doğrulandı.**

```
# A) doğrulanmış baseline projesinden (SHA-256 manifest'e karşı kontrol edilir)
python scripts/import_vendor_platform.py --from-baseline ../BFI-AIEB-SF2-TEST
# B) ya da Libero "Export Firmware" çıktısından (bkz. bölüm 7)
python scripts/import_vendor_platform.py --from-export build/fpga/<build>/firmware/firmware
```
Sonuç `third_party/microchip/platform/` klasörüne yazılır (git ve release dışında).

## 4. Build

### 4.1 Host build: testler. **Doğrulandı.**
PATH'te gcc, cmake ve ninja olmalı. Alternatif olarak bölüm 6'daki `ci.py` bunları kendisi bulur.
```
cmake --preset host-gcc
cmake --build --preset host-gcc
ctest --preset host-gcc
```

### 4.2 Target build: SmartFusion2 ELF dosyaları. **Doğrulandı.**
```
cmake --preset target-sf2
cmake --build --preset target-sf2
```
Çıktılar `build/target-sf2/`:

| ELF | İçerik |
|---|---|
| `examples/example_spi_a429.elf` | SPI ARINC 429 örneği |
| `examples/example_pl_a429.elf` | PL ARINC 429 örneği (iç loopback) |
| `examples/example_pl_a429_echo.elf` | PL ARINC 429 örneği, harici hat ve echo |
| `examples/example_rs422.elf` | RS-422 örneği |
| `examples/example_integrated.elf` | üç arayüz birlikte |
| `tests/hardware/aieb_hw_test.elf` | donanım test uygulaması |
| `tests/hardware/aieb_hw_stress.elf` | stres varyantı |

Hepsi eSRAM için linklenir (64 KB). Bellek kullanımı: `reports/build/target_sizes.txt`.

## 5. Testler

| Komut | Ne yapar | Durum |
|---|---|---|
| `ctest --preset host-gcc` | unit (34), integration (60), regression (8) | doğrulandı |
| `build/host-gcc/tests/aieb_unit_tests.exe --junit out.xml` | tek executable + JUnit XML | doğrulandı |
| `python scripts/ci.py --steps coverage` | coverage build, gcovr HTML/XML/JSON/txt, eşik kontrolü | doğrulandı |
| `python scripts/ci.py --steps sanitize` | MSVC + AddressSanitizer ile tüm testler | doğrulandı |
| `python scripts/ci.py --steps static` | MSVC `/analyze` + cppcheck (exhaustive) | doğrulandı |
| `python scripts/gen_regression_golden.py --baseline ../BFI-AIEB-SF2-TEST` | golden trace'leri baseline'dan yeniden üretir (yalnızca bilerek yeniden baseline için) | doğrulandı |

**Coverage çıktıları** (`reports/coverage/`):
- `html/index.html`,
- `coverage.xml` (Cobertura),
- `coverage.json`, `coverage_summary.json`,
- `coverage.txt`.

**Eşikler:** line ≥ %90, branch ≥ %85, function ≥ %95.

**Exclusion politikası.** Coverage'a yalnızca `src/hal`, `src/drivers`, `src/util` ve `src/simple` (sade arayüzün portable kısmı) girer. Dışarıda kalanlar ve gerekçeleri:
- test kodu, mock ve stub'lar: üretim kodu değil;
- CUnit ve vendor kodu: üçüncü taraf;
- `src/port/sf2` ve `src/simple/bfi_aieb_hal_sf2.c`: vendor header'ları ve inline assembly nedeniyle host'ta derlenemez; donanım testleriyle (TC-0400..0434) ve inceleme ile (TC-0611) doğrulanır.

Derleyicinin üretip hiçbir yoldan erişilemeyen branch'ler `--exclude-unreachable-branches` ile dışlanır.

## 6. CI: tek komut

```
python scripts/ci.py                          # varsayılan adımlar (donanım ve lisans gerekmez)
python scripts/ci.py --with-sim               # + QuestaSim testbench'leri (lisans gerekir)
python scripts/ci.py --steps target --with-hw # + kart ve Ballard testleri
python scripts/ci.py --with-docs --release    # + PDF/doküman ve release arşivi
```

**Varsayılan adımlar:**
- **Kontroller:** regmap, pins, timing, bitstream, fpga_repro, inspect.
- **Build ve testler:** host, coverage, sanitize, target.
- **Analiz:** no_heap, warnings, static.
- **Baseline ve traceability:** baseline, trace.

**Çıktılar:**
- `reports/ci/checks.json` ve `reports/ci/ci_summary.md`,
- JUnit: `reports/tests/*.xml` ve `reports/ci/*.ctest.xml`.

**Çıkış kodu:** FAIL varsa 1. NOT RUN, eksik araç veya donanım demektir; çıkış kodunu bozmaz, raporda görünür. Jenkins, GitLab CI ve GitHub Actions'ta tek adım olarak `python scripts/ci.py` çalıştırılır; `reports/` artifact olarak alınır. **Doğrulandı** (yerel).

## 7. FPGA

| Komut | Açıklama | Durum |
|---|---|---|
| `python fpga/scripts/fpga.py cores` | Libero vault'una gerekli IP core'ları indirir (yeni bilgisayarda bir kez) | doğrulanmadı (core'lar bu bilgisayarda zaten vardı) |
| `python fpga/scripts/fpga.py all` | projeyi `fpga/work/sf2_aieb` içinde sıfırdan oluşturur ve build eder: synthesis, P&R, timing, bitstream, pin raporu, firmware export, pin kontrolü | doğrulandı (yaklaşık 5 dk) |
| `python fpga/scripts/fpga.py build` | mevcut projeyi yeniden build eder | doğrulandı (`all` içinde) |
| `python fpga/scripts/fpga.py info` | karttaki tasarımın adı, checksum ve USERCODE değerini okur (yalnızca okuma) | doğrulanmadı |
| `python fpga/scripts/fpga.py program --bitstream <dir> --yes` | **karttaki FPGA'yı değiştirir** | bilinçli olarak çalıştırılmadı |
| `python fpga/sim/run_sim.py` | IP core testbench'leri (4 adet) | doğrulandı, 4/4 PASS |
| `python scripts/gen_regmap.py` / `--check` | register map'ten header ve LaTeX üretir / VHDL ve Tcl ile tutarlılığı kontrol eder | doğrulandı |

**Libero projesini GUI'de açmak:** `fpga.py create` sonrası `fpga/work/sf2_aieb/sf2_aieb.prjx` dosyası Libero SoC 2025.2 ile açılır.

**Bitstream seçimi:**

| Klasör | Durum | Kullanım |
|---|---|---|
| `fpga/bitstream/baseline/6B0EDA7A/` | donanımda doğrulanmış, değişmez | **varsayılan** |
| `fpga/bitstream/candidates/<signature>/` | paket script'leriyle üretilmiş; `metadata.json` içinde "not hardware verified" | candidate 6B0EFDBE'nin fabric digest'i baseline ile aynı, ama dosyası karta yüklenip test edilmedi |

**Programlama (FlashPro5).**
- **Seçenek 1:** Libero GUI'de "Run PROGRAM Action".
- **Seçenek 2:** FlashPro Express ile `bitstream/sf2_aieb.stp`.
- **Script:** `fpga.py program` projenin son bitstream'ini yazar. Baseline'ı tekrar yüklemek için STAPL dosyası FlashPro Express ile seçilir.

Programlamadan sonra `fpga.py info` ile USERCODE kontrol edilir. eNVM'e dokunulmaz.

**Register map'i değiştirmek:**
1. `fpga/regmap/aieb_fpga_regmap.yaml` dosyasını düzenle;
2. `python scripts/gen_regmap.py` çalıştır;
3. `--check` ile VHDL ve Tcl'e karşı doğrula.

Sürücüler yalnızca üretilen `config/generated/aieb_fpga_map.h` dosyasını kullanır.

## 8. Donanım

### 8.1 Kart hazırlığı
- **Kart ve bitstream:** M2S090TS-EVAL-KIT + AIEB, baseline bitstream 6B0EDA7A yüklü.
- **Jumper'lar:** AIEB'de P18 = 2-3 (PL SPI), P19 = 2-3.
- **Bağlantı:** FlashPro5 USB'si takılı. Konsol MMUART_1, FlashPro5 kanal D'dedir (Windows'ta bir COM portu, örneğin COM19).
- **FlashPro5 tek programla kullanılabilir.** SoftConsole veya VS Code debug oturumu, Libero GUI ya da FlashPro Express açıksa kapatılmalıdır.

### 8.2 Uygulama yükleme ve çalıştırma
`hw_run.py`, ELF'i OpenOCD + GDB ile eSRAM'e yükler ve çalıştırır; **eNVM'e yazmaz**. Reset sonrası eNVM'deki uygulama tekrar açılır.

```
# Konsolu seri porttan okuyarak (port boş olmalı)
python scripts/hw_run.py --elf build/target-sf2/tests/hardware/aieb_hw_test.elf --log reports/hardware/aieb_hw_test.log --results reports/hardware/aieb_hw_test.json
# Konsol portu meşgulse (örneğin SoftConsole terminali açıksa): rapor RAM'den GDB ile okunur
python scripts/hw_run.py --gdb-log --elf build/target-sf2/tests/hardware/aieb_hw_test.elf --results reports/hardware/aieb_hw_test.json
# Örnekler: belirli bir süre çalıştırıp çıktıyı al
python scripts/hw_run.py --gdb-log --seconds 6 --elf build/target-sf2/examples/example_pl_a429.elf --log reports/hardware/examples/example_pl_a429.log
```
`--gdb-log` modu: **doğrulandı**. Seri port modu: baseline'daki aynı mantıkla yazıldı, ancak bu çalışmada COM19 başka bir programda olduğu için **doğrulanmadı**.

### 8.3 Donanım testleri
| Test | Komut | Bağlantı |
|---|---|---|
| AIEB-TC-0400..0415 | `hw_run.py --gdb-log --elf .../aieb_hw_test.elf --results reports/hardware/aieb_hw_test.json` | yalnızca kart + AIEB. TC-0413 için RS-422 çapraz kablo (CH2 TX→CH3 RX, CH3 TX→CH2 RX) gerekir; kablo yoksa NOT RUN. |
| AIEB-TC-0416 (stres) | `hw_run.py --gdb-log --elf .../aieb_hw_stress.elf --results reports/hardware/aieb_hw_stress.json` | kart + AIEB |
| AIEB-TC-0420/0421 (Ballard) | `python tests/hardware/host/ballard_pl_echo_test.py` | Ballard CH12→HI-8591 #1, CH13→HI-8591 #2, HI-8596 #1→CH00, HI-8596 #2→CH01, GND |
| AIEB-TC-0430..0434 (örnekler) | `python tests/hardware/host/examples_check.py` | yalnızca kart + AIEB; dört örneği sırayla yükler, çıktılarını kontrol eder |

**Beklenen çıktı** (kısaltılmış; her case'in tam log'u `reports/hardware/aieb_hw_test.log` içinde):
```
== AIEB HAL on hardware ==
  * AIEB-TC-0400 HAL init and device presence
        HI-3593 #1: present, TX FIFO 32, RX FIFO 32, RX interrupt yes
        ARINC 429 IP core: present, TX FIFO 32, RX FIFO 64, RX interrupt yes
      => PASS (29 ms)
  * AIEB-TC-0406 IP core internal loopback, high speed, timing
        16 words: 5748 us measured, 5760 us expected (36 bit times per word)
      => PASS (20 ms)
  * AIEB-TC-0413 RS-422 external cross loopback CH2 <-> CH3
        skipped: no data on either path: RS-422 cross cable (CH2 <-> CH3) not fitted
      => SKIP
== SUMMARY: 15 passed, 0 failed, 1 skipped -> PASSED ==
```

### 8.4 Debug
- **SoftConsole:** "File > Import > C/C++ > C/C++ Executable" ile ELF seç. Debug konfigürasyonunda OpenOCD argümanları `-c "set DEVICE M2S090" -f board/microsemi-cortex-m3.cfg`, GDB başlangıç komutları `scripts/gdb/run-esram.gdb` dosyasındaki `monitor reset init`, `load` ve SP/VTOR ayarlarıdır. **Doğrulanmadı.** Baseline'daki SoftConsole projeleri (örnek 01..05) aynı yöntemi kullanır.
- **Sadece yükle ve çalıştır:** `hw_run.py` (yukarıda).

## 9. Kütüphaneyi kendi projene entegre etmek

**CMake ile (önerilen, sade arayüz):**
```cmake
add_subdirectory(path/to/AIEB_Development_Package aieb EXCLUDE_FROM_ALL)
aieb_add_sf2_app(my_app src/main.c)                              # SmartFusion2 ELF (eSRAM + eNVM link)
target_link_libraries(my_app PRIVATE bfi_aieb_hal_sf2)           # sade arayüz + HAL + SF2 port
```
Tam API'yi doğrudan kullanmak için: `target_link_libraries(my_app PRIVATE aieb_hal aieb_console aieb_port_sf2)`. Hazır bir tüketici proje örneği: `../BFI-AIEB-EXAMPLE`.

**CMake olmadan derlenecek kaynaklar:**
- `src/simple/bfi_aieb_hal.c` (+ SF2 için `src/simple/bfi_aieb_hal_sf2.c`),
- `src/hal/*.c`,
- `src/drivers/{a429/a429_word.c, a429ip/*.c, hi3593/*.c, ringbuf/ringbuf.c, io/*.c}`,
- SF2 için `src/port/sf2/*.c`.

**Include yolları:** `include`, `config`, `config/generated`, `src/drivers`, `src/util`, `src/simple`, `src/port` (SF2).

**Başlatma, sade arayüz ile:** tek çağrı yeterlidir: `BFI_AIEB_HAL_Init(NULL)` (bölüm 11.0).

**Başlatma, tam API ile:**
```c
#include "aieb_hal.h"
#include "aieb_port_sf2.h"

static aieb_hal_port_t port;

int main(void)
{
    aieb_port_sf2_init(&port);            /* clock, GPIO safe states, console, SPI, UART, interrupts */
    if (aieb_hal_init(&port) != AIEB_OK) { /* port description invalid or HAL already initialised */ }
    /* channels: aieb_hal_a429_tx_open / rx_open / aieb_hal_rs422_open ... */
}
```

**Farklı bir kart veya MCU için:**
1. kendi port'unu yaz: `aieb_hal_port_t` doldur, `io_time_*` fonksiyonlarını sağla, kesmelerden `aieb_hal_a429_spi_rx_isr()` / `aieb_hal_a429_pl_isr()` çağır;
2. `config/aieb_board_<ad>.h` oluştur.

HAL ve sürücüler değişmez.

## 10. Donanım konfigürasyonu
| Değiştirilecek şey | Dosya |
|---|---|
| Pin, GPIO numarası, SPI saati, ACLKDIV, konsol baud, RS-422 buffer'ları | `config/aieb_board_sf2.h` |
| FPGA adresleri, kesme hatları, IP register'ları | `fpga/regmap/aieb_fpga_regmap.yaml` → `scripts/gen_regmap.py` |
| HAL kapasiteleri (kuyruk derinliği, RS-422 baud aralığı, kanal sayıları) | `config/aieb_hal_config.h` (ya da `-D` ile) |
| FPGA pin ataması | `fpga/constraints/aieb_sf2_pins.csv` (tek kaynak; PDC buradan üretilir) |

HI-8596/HI-8591 #1 ve #2 numaraları fiziksel AIEB kablolamasına göredir. Pin belgesi bunları ters adlandırır; CSV'de iki ad da tutulur.

## 11. API kullanımı

### 11.0 Sade arayüz: `BFI_AIEB_HAL` (önerilen)
Tek include, `bool` dönen birkaç fonksiyon. Kanal açma, kelime formatı, parity, alıcı senkronizasyonu ve satır tamponlama modülün içindedir.
```c
#include "bfi_aieb_hal.h"

int main(void)
{
    BFI_AIEB_Config cfg = BFI_AIEB_HAL_DefaultConfig();       /* 100 kbit/s, 115200 baud, envanter yazılır */
    BFI_AIEB_Timer t = BFI_AIEB_HAL_TimerStart(1000u);
    BFI_A429_Msg msg;
    char line[64];

    cfg.a429_loopback = true;                                 /* kablo olmadan dene */
    if (!BFI_AIEB_HAL_Init(&cfg)) {                           /* platform, console, HAL, tüm kanallar */
        BFI_AIEB_HAL_Halt("initialisation failed");           /* "STOPPED: ... (AIEB_ERR_...)" */
    }
    for (;;) {
        if (BFI_AIEB_HAL_TimerExpired(&t)) {
            BFI_AIEB_HAL_A429_Send(BFI_A429_TX_PL1, 0310u, 1234u);          /* label + data */
            BFI_AIEB_HAL_RS422_Printf(BFI_RS422_CH2, "tick\r\n");
            BFI_AIEB_HAL_LedToggle(0u);
        }
        if (BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_PL1, &msg)) {
            BFI_AIEB_HAL_A429_Print("RX", &msg);   /* RX W=... L=310 SDI=0 D=004D2 SSM=3 P=ok */
        }
        if (BFI_AIEB_HAL_RS422_ReadLine(BFI_RS422_CH2, line, sizeof(line))) {
            BFI_AIEB_HAL_Print("RS-422: %s\r\n", line);
        }
    }
}
```

| Grup | Fonksiyonlar |
|---|---|
| Başlatma | `DefaultConfig`, `Init(cfg | NULL)`, `DeInit` |
| ARINC 429 | `A429_Send(tx, label, data)`, `A429_SendMsg(tx, &msg)`, `A429_Receive(rx, &msg)`, `A429_Print(tag, &msg)` |
| RS-422 | `RS422_Send(ch, text)`, `RS422_Printf(ch, fmt, ...)`, `RS422_ReadLine(ch, line, size)` |
| Console, zaman, durum | `Print(fmt, ...)`, `TimerStart`, `TimerExpired`, `PrintInventory`, `PrintStatus`, `LastError` |
| Kart | `Led(n, on)`, `LedToggle(n)`, `Halt(why)` |

- **Kanallar:** `BFI_A429_TX_SPI1..3`, `BFI_A429_TX_PL1..2`, `BFI_A429_RX_SPI1_1..SPI3_2`, `BFI_A429_RX_PL1..2`, `BFI_RS422_CH2`, `BFI_RS422_CH3`.
- **Kelime:** `Send` SDI 0, SSM 3 ve odd parity ile gönderir. `Receive` label, SDI, data, SSM, `parity_ok` ve ham kelimeyi verir. Parity iki backend'de de yazılımda üretilir ve kontrol edilir; hatalı kelime de teslim edilir (`parity_ok = false`).
- **Hata:** `false` dönüşünde neden `BFI_AIEB_HAL_LastError()` ile okunur. `Receive` ve `ReadLine` için `false` çoğunlukla "veri yok" demektir; bu hata sayılmaz.
- **Bulunamayan cihazlar:** atlanır, envanterde `NOT DETECTED` görünür. O cihazın kanalları `AIEB_ERR_STATE` döner.

Aşağıdaki 11.1–11.5 bölümleri tam özellikli `aieb_hal_*` API'sini anlatır. Label filtresi, gap, kanal bazında hız ya da donanım parity'si gerektiğinde kullanılır.

### 11.1 SPI ARINC 429 (HI-3593)
```c
const aieb_a429_tx_config_t tx = { AIEB_A429_SPEED_HIGH, false, 0u };   /* gap 0 = 4 bit (sabit) */
const aieb_a429_rx_config_t rx = { AIEB_A429_SPEED_HIGH, false };
aieb_hal_a429_tx_open(AIEB_A429_TX_SPI1, &tx);
aieb_hal_a429_rx_open(AIEB_A429_RX_SPI1_1, &rx);

uint32_t w = a429_make(0310u, 0u, 1234u, A429_SSM_BNR_NORMAL);         /* wire-order word, odd parity */
aieb_status_t st = aieb_hal_a429_transmit(AIEB_A429_TX_SPI1, w);       /* AIEB_ERR_FULL: try again later */

uint32_t in;
while (aieb_hal_a429_receive(AIEB_A429_RX_SPI1_1, &in) == AIEB_OK) {
    uint8_t label = a429_label(in);   uint32_t data = a429_data(in);
}
```
- **Kesme modu:** RxINT ile kesme destekli alım port otomatik sağlar.
- **Parity check:** SPI'da kelime teslim edilir, bit 32 hata bayrağıdır (1 = parity hatası).

### 11.2 PL ARINC 429 (IP core, HI-8596 / HI-8591)
```c
const aieb_a429_tx_config_t tx = { AIEB_A429_SPEED_LOW, true, 8u };    /* 12.5k, parity by the core, gap 8 */
aieb_hal_a429_tx_open(AIEB_A429_TX_PL1, &tx);
aieb_hal_a429_rx_open(AIEB_A429_RX_PL1, &rx);
const uint8_t labels[] = { 0201u, 0310u };
aieb_hal_a429_rx_set_label_filter(AIEB_A429_RX_PL1, labels, 2u);       /* 0 labels = filter off */
```
- **Alıcı senkronizasyonu:** alıcı, açıldıktan sonra ilk kelimeyi 1,5 bit süresi NULL gördükten sonra kabul eder. İç loopback'te ilk kelimeden önce 3 bit süresi bekle: `io_delay_us(30)` (yüksek hız) / `io_delay_us(240)` (düşük hız).
- **Parity check:** PL'de hatalı kelimeyi çekirdek düşürür ve `parity_errors` sayacı artar.

### 11.3 RS-422
```c
const aieb_rs422_config_t cfg = { 115200u };
uint32_t actual;
aieb_hal_rs422_open(AIEB_RS422_CH2, &cfg, &actual);                     /* actual = 115207 */
aieb_hal_rs422_write_all(AIEB_RS422_CH2, (const uint8_t *)"hello\r\n", 7u, 100u);  /* timeout 100 ms */
uint8_t buf[32]; size_t n;
if (aieb_hal_rs422_read(AIEB_RS422_CH2, buf, sizeof buf, &n) == AIEB_OK) { /* n bytes */ }
uint32_t err;
aieb_hal_rs422_get_errors(AIEB_RS422_CH2, &err);                        /* AIEB_RS422_ERR_* */
```

### 11.4 Hata yönetimi
Her fonksiyon `aieb_status_t` döner. `aieb_status_str(st)` İngilizce adını verir.

| Kod | Anlamı |
|---|---|
| `AIEB_ERR_PARAM` | geçersiz kanal, NULL pointer veya aralık dışı değer |
| `AIEB_ERR_STATE` | HAL başlatılmamış, ya da kanal açık değil / zaten açık |
| `AIEB_ERR_DEVICE` | cihaz yok, ya da register geri okuması tutmuyor |
| `AIEB_ERR_BUS` | SPI transferi başarısız |
| `AIEB_ERR_UNSUPPORTED` | özellik bu backend'de yok |
| `AIEB_ERR_FULL` | TX FIFO dolu; kelime yazılmadı, sonra tekrar dene |
| `AIEB_ERR_EMPTY` | alınmış veri yok |
| `AIEB_ERR_TIMEOUT` | süre doldu |

Asenkron hatalar (parity, frame, overflow, kuyruk taşması, SPI hatası) `*_get_status` sayaçlarında görünür.

### 11.5 Loopback
```c
aieb_hal_a429_set_loopback(AIEB_A429_DEV_SPI1, true);   /* HI-3593 SELFTEST: TX -> RX1, ~TX -> RX2 */
aieb_hal_a429_set_loopback(AIEB_A429_DEV_PL, true);     /* IP core: TXn -> RXn, hatlar NULL */
```
Cihaz yetenekleri `aieb_hal_a429_get_device_info()` ile sorgulanır: label filter, gap, parity davranışı, RX2 complement, kesme modu.

## 12. Örnek uygulamalar ve beklenen çıktılar
Örnekler yalnızca sade arayüzü (`bfi_aieb_hal.h`) kullanır. Her biri 30–60 satırdır. Hepsi `examples/` altındadır ve `cmake --build --preset target-sf2` ile derlenir. Çıktılar kartta 02.12.2026'da alındı (`reports/hardware/examples/*.log`). Ayrıntı: [examples/README.md](examples/README.md).

| Örnek | Ne yapar | Bağlantı |
|---|---|---|
| `spi_a429` | HI-3593 #1: 500 ms'de bir label 310 gönderir, SELFTEST loopback ile RX1/RX2'den okur | yok (`-DEXAMPLE_INTERNAL_LOOPBACK=0`: harici hat) |
| `pl_a429` | IP core: TX1 label 201, TX2 label 221, 200 ms periyot; iç loopback; 10 s'de bir `PrintStatus` | yok |
| `pl_a429_echo` | aynı uygulama: harici hat; yabancı kelimeleri aynı kanaldan geri gönderir | Ballard (bölüm 8.3) |
| `rs422` | iki kanaldan saniyede bir satır gönderir, gelen satırları yazar | RS-422 karşı taraf veya çapraz kablo |
| `integrated` | SPI label 205 → PL TX1 label 206 → PL RX1; saniyede bir rapor console'a ve RS-422 CH2'ye; LED 0 yanıp söner | yok |

Her örnek aynı açılış envanteriyle başlar:
```
== AIEB board (AIEB HAL 1.1.0) ==
Devices:
  HI-3593 #1 (SPI): present, 1 TX / 2 RX, internal loopback
  HI-3593 #2 (SPI): present, 1 TX / 2 RX, internal loopback
  HI-3593 #3 (SPI): present, 1 TX / 2 RX, internal loopback
  ARINC 429 IP core (PL): present, 2 TX / 2 RX, internal loopback
  RS422_2: open, 115200 baud (actual 115207), 8N1
  RS422_3: open, 115200 baud (actual 115207), 8N1
ARINC 429: 100 kbit/s
```
```
Example spi_a429: HI-3593 #1 sends label 310 every 500 ms
TX  label 310 data 0
RX1 W=60000013 L=310 SDI=0 D=00000 SSM=3 P=ok
RX2 W=9FFFFFEC L=067 SDI=3 D=7FFFF SSM=0 P=ok
```
```
Example pl_a429: TX1 label 201, TX2 label 221 every 200 ms, echo off
  TX PL1: sent 1, fifo full 0, bus errors 0
  RX PL1: received 1, lost 0, parity 0, frame 0, overflow 0, bus 0
RX1 W=E0000081 L=201 SDI=0 D=00000 SSM=3 P=ok
RX2 W=60000089 L=221 SDI=0 D=00000 SSM=3 P=ok
```
```
Example integrated: SPI label 205 -> PL label 206, report on RS422_2
GW sent=10 forwarded=10 arrived=10
GW sent=20 forwarded=20 arrived=20
```
```
Example rs422: a line every second on RS422_2 and RS422_3
[RS422_3 RX] hello from RS422_2        (yalnızca çapraz kablo ile; bu çalışmada kablo yoktu)
```

## 13. Doküman üretimi
```
python scripts/trace.py            # önce traceability verisi
python scripts/gen_docs.py         # LaTeX tabloları (docs/*/generated) - doğrulandı
python scripts/gen_docs.py --pdf   # + PDF (docs/pdf/*.pdf) - LaTeX motoru gerekir
doxygen docs/api/Doxyfile          # API dokümanı -> docs/api/html
```
- **LaTeX motoru:** tectonic (`.tools/tectonic/tectonic.exe` ya da PATH) veya `latexmk`/`pdflatex`.
- **Bu çalışmada:** tectonic 0.15.0, Doxygen 1.12.0 ve cppcheck 2.16.0 paket içi `.tools/` altında portable olarak kullanıldı: 6/6 PDF, Doxygen HTML (0 uyarı), cppcheck 0 bulgu. **Doğrulandı.**
- **Not:** tectonic ilk çalıştırmada gerekli TeX paketlerini internetten indirir ve önbelleğe alır.

## 14. Traceability
```
python scripts/trace.py --strict    # --strict: FAIL sonucu varsa da hata kodu döner
```
**Çıktılar:**
- `docs/traceability/TRACEABILITY_MATRIX.csv`, `.md`, `traceability.json`,
- PDF: `TRACEABILITY_MATRIX.pdf`.

**Kontroller:**
- tekrarlanan ID, bilinmeyen referans, geçersiz parent,
- doğrulaması olmayan requirement, requirement'ı olmayan test,
- implementation'ı olmayan requirement, eksik dosya.

**Yeni requirement eklemek:**
1. YAML'e ekle;
2. kodda `@requirement`, testte `@test` / `@verifies` etiketlerini kullan;
3. `trace.py` çalıştır.

## 15. Release paketi
```
python scripts/make_release.py                  # release/AIEB_Development_Package_v1.1.0.zip + SHA256SUMS + RELEASE_MANIFEST.json
python scripts/make_release.py --verify         # arşivi açar, checksum'ları ve taşınabilirliği (build + test) doğrular
```
Arşivde vendor dosyaları, `.tools/`, `build/` ve `fpga/work/` bulunmaz. Ayrıntı: `RELEASE_NOTES.md`.

## 16. Sorun giderme
| Belirti | Neden / çözüm |
|---|---|
| `OpenOCD could not connect` | Kart kapalı ya da FlashPro5 başka bir programda: SoftConsole/VS Code debug oturumu, Libero GUI. Programı kapat, USB'yi çıkarıp tak. |
| `console port COMx cannot be opened` | Portta bir terminal açık. Terminali kapat ya da `--gdb-log` kullan. |
| `SmartFusion2 platform files not found` | Bölüm 3'teki import adımını çalıştır. |
| gcovr `maximum recursion depth exceeded` | gcovr 8.x + Python 3.14 uyumsuz. `pip install gcovr==7.2`. |
| gcovr `could not infer a working directory` | `--gcov-executable` yolunu ileri eğik çizgiyle ver (`ci.py` bunu yapar). |
| MSVC: `C atomic support is not enabled` | `/experimental:c11atomics` gerekir (CMakeLists'te tanımlı). |
| IP core alıcısı ilk kelimeyi kaçırıyor | Alıcı açıldıktan sonra 1,5 bit süresi NULL gerekir. İlk kelimeden önce 3 bit süresi bekle (bölüm 11.2). |
| `ARINC 429 IP core not found` | FPGA'da `aieb_top` tasarımı yüklü değil. Baseline bitstream'i yükle. |
| HI-3593 `not detected` | AIEB bağlı değil ya da beslemesi yok; P18 = 2-3 değil. |
| `LM_LICENSE_FILE is not set` | Libero lisans sunucusunu ortam değişkenine ekle (örnek: `1702@sunucu`). |
| Libero `No programmer is connected` | Eski bir Libero GUI süreci FlashPro'yu tutuyor. Kapat, USB'yi yeniden tak. |

## 17. Komutların doğrulama durumu
**Doğrulanan komutlar (01.12.2026, 1.1.0 için 02.12.2026'da tekrarlandı):**
- **Build ve test:** `import_vendor_platform.py`, CMake preset'leri (host-gcc, target-sf2), `ctest`.
- **CI:** `ci.py` (varsayılan adımlar ve `--steps`).
- **Kaynak üretimi ve kontroller:** `gen_regmap.py`, `gen_regression_golden.py`, `trace.py`, `gen_docs.py` (tablolar), `baseline_snapshot.py --verify`.
- **FPGA:** `fpga.py all`, `run_sim.py`.
- **Donanım:** `hw_run.py --gdb-log` (test ve örnekler), `ballard_pl_echo_test.py`, `examples_check.py`.

**Doğrulanmayanlar:**
- `fpga.py cores`, `fpga.py info`, `fpga.py program` (programlama bilinçli olarak yapılmadı),
- `hw_run.py` seri port modu (port meşguldü),
- SoftConsole import akışı,
- Linux kullanımı,
- (`gen_docs.py --pdf`, `doxygen` ve cppcheck doğrulandı.)
