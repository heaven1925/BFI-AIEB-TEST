# Repository analizi (baseline: BFI-AIEB-SF2-TEST)

Paket oluşturulmadan önce baseline projenin analiz sonucu. Dosya listesi ve SHA-256 değerleri `docs/baseline/BASELINE_MANIFEST.json` içinde.

## 1. FPGA

| Konu | Baseline'daki durum |
|---|---|
| Proje yapısı | Libero projesi tamamen Tcl ile üretiliyor (`libero/scripts`): `settings.tcl`, `create_project.tcl` (367 satır), `build.tcl`, `download_cores.tcl`, `export_firmware.tcl`, `program.tcl`. Üretilen proje `libero/work` (git dışı). |
| Libero sürümü | Libero SoC 2025.2 (lisans: kullanıcının `LM_LICENSE_FILE` değişkenindeki floating sunucu) |
| Cihaz | M2S090TS, 484 FBGA, -1, 1.2 V, COM |
| HDL | `libero/hdl/a429_ip_aieb.vhd` (IP wrapper), `libero/hdl/uart_rx_irq.v` (RXRDY ve hata kenarı kesmesi); kullanıcı IP'si `libero/external/a429_ipcore` (a429_pkg, a429_fifo, a429_tx, a429_rx, a429_apb + 4 testbench + syn/) |
| IP core'lar | SmartFusion2 MSS (System Builder `aieb_sb`, FIC_0 direct), COREAHBTOAPB3, CoreAPB3, CoreUARTapb ×2, CORESPI ×3, CoreResetP, CCC |
| Pin kısıtları | `libero/pins/aieb_sf2_pins.csv` (tek kaynak; 42 port). PDC bu dosyadan üretiliyor. `check_pins.py` pin raporunu ve AIEB pin belgesini kontrol ediyor. |
| Timing kısıtları | `derive_constraints_sdc` (CCC'den türetilen 100 MHz GL0). Baseline build: GL0 en kötü setup slack +3.702 ns, ihlal yok. |
| Register map | APB slot 0..5 (0x50000000 + slot × 0x1000). IP core register'ları VHDL'de, sürücüde (`a429ip.c`) elle tanımlıydı. Paket bunu tek kaynağa (YAML) taşıdı. |
| Bitstream | `build/fpga/latest/bitstream/sf2_aieb.stp`, signature 6B0EDA7A, raporlar `build/fpga/latest/reports` |
| MSS | MMUART_1 → özel pinler (konsol). MSS_SPI_1 fabric modunda, pinsiz (yalnızca iç loopback testi). MSS GPIO: LED, CS_N, MR, RxINT. |

## 2. Arayüzler

| Arayüz | Uygulama |
|---|---|
| SPI ARINC 429 | 3 × HI-3593, her biri kendi CORESPI'sinde (PL SPI, mode 0, 1.5625 MHz). CS_N GPIO ile sürülüyor, MR ortak. RxINT pinleri MSS GPIO kesmesine bağlı. |
| PL ARINC 429 | IP core: 2 TX → HI-8596 (TX1IN/TX0IN/SLP), 2 RX ← HI-8591 (ROUTA/ROUTB). FIFO'lar, label filter, iç loopback, tek seviye kesmesi (MSS_INT_F2M[4]). |
| RS-422 | 2 × CoreUARTapb (CH2, CH3), SN65HVD33 transceiver, fractional baud, kesme destekli ring buffer |
| Kesmeler | MSS_INT_F2M[0..3]: UART RX/TX; [4]: IP core; GPIO 17..22: HI-3593 RxINT |
| Clock / reset | FIC_0 APB 100 MHz (GL0), M3 ~100 MHz, SysTick 1 ms. CoreResetP. GPIO reset değerleri: LED=1, CS_N=1, MR=0. |

## 3. Yazılım

| Konu | Baseline'daki durum |
|---|---|
| Katmanlar | `firmware/lib` (taşınabilir: io arayüzleri, hi3593, a429ip, a429, ringbuf, console, testkit, a429link) → `port/sf2` → `board/aieb_sf2` (composition root) → `tests` → `apps/aieb_test` |
| Sürücüler | hi3593 (+rxq), a429ip (+rxq), a429_word, ringbuf, io_spi / io_serial yardımcıları, sf2_corespi, sf2_coreuart, sf2_gpio, sf2_mmuart, sf2_time |
| Test uygulamaları | `apps/aieb_test` (testkit; 41 case, konsol), örnekler 01..05 (SoftConsole projeleri), host araçları `tools/ballard` (Ballard link testleri, terminal) |
| Build sistemi | GNU make (`firmware/Makefile`, SoftConsole make), PowerShell script'leri (`scripts/*.ps1`), VS Code görevleri. Host build ve unit test altyapısı yoktu. |
| Dış bağımlılıklar | Microchip platform dosyaları (CMSIS, HAL, MSS sürücüleri, sys_config; Libero export), SoftConsole CMSIS core, Ballard BTIDriver (Python), pyserial |

## 4. Bilinen kısıtlar (baseline)
- RS-422 hat testleri dış kablo olmadan başarısız oluyor (SN65HVD33'te iç loopback yok).
- MSS SPI yolu (J38) AIEB'de kullanılmıyor.
- `io_delay_ms` en fazla 1 ms erken dönebiliyor. Paket analizi sırasında bulundu ve düzeltildi (DECISIONS D-04).
- Requirement, traceability, host unit test, coverage ve statik analiz yoktu.
- Microchip platform dosyalarının redistribution koşulları belirtilmemiş.
- IP core'un public repoda yayınlanıp yayınlanamayacağı henüz onaylanmadı.
