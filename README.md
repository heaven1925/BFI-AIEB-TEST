# BFI-AIEB Test

BFI-AIEB kartının STM32F407G-DISC1 (Discovery) ile donanım doğrulama testleri. Nihai üründe kart bir Smartfusion2 SoC ile sürülecek; bu depo, o aşamadan önce kart üzerindeki arayüz entegrelerini doğrulamak için yazılan test yazılımını ve araçlarını içerir.

Doğrulanan birimler:

- 3 × HI-3593 (ARINC 429, 1 verici + 2 alıcı), ortak SPI ve entegre başına ayrı CS
- 2 × SN65HVD33 (RS-422), UART üzerinden

Bu README, çalışmaya yeni bir oturumda (ya da başka bir bilgisayarda) kaldığı yerden devam edebilmek için yazıldı. Son güncelleme: 29.11.2026.

## Durum

| Test | AIEB-1 | AIEB-2 |
|---|---|---|
| RS-422 öz-loopback (her SN65 kendi içinde) | Geçti | Denenmedi |
| RS-422 çapraz (RS422_2 ↔ RS422_3) | Geçti | Geçti |
| HI-3593 SPI yazmaç yaz/oku (#1, #2, #3) | Geçti | Geçti |
| HI-3593 iç test (SELFTEST, #1, #2, #3) | Geçti | #2 geçti; #1 ve #3 ayrıca denenmedi |
| Dış ARINC: #1 TX | Geçti | Geçti (→ #3 RX1) |
| Dış ARINC: #2 TX | Geçti | Geçti (→ #3 RX1 ve #3 RX2) |
| Dış ARINC: #3 TX | Geçti | Geçti (→ #3 RX2) |
| Dış ARINC: #1 RX1 / RX2 | Geçti | Denenmedi |
| Dış ARINC: #2 RX1 / RX2 | Geçti | Denenmedi |
| Dış ARINC: #3 RX1 / RX2 | Geçti | Geçti |

Sıradaki olası işler:

1. AIEB-2'de kalan kanallar: #1 RX1/RX2, #2 RX1/RX2.
2. Üç vericinin de bağlı olduğu tam halka bağlantıyla `ext_loopback.gdb` (6 bağlantı, `g_a429_ext_expected_links = 6`).
3. Test raporu (`docs/` altında).

### #2 TX hatası hakkında not

İki kartta da uzun süre "#2 TX hattan hiçbir şey göndermiyor" (0/4) sonucu alındı. Entegrenin iç testi geçiyor, TX FIFO boşalıyordu; alıcılar ve kablo başka vericilerle çalışıyordu. Sonunda #2 TX ucundaki bağlantı sökülüp yeniden yapıldığında iki kartta da 4/4 geldi; aynı betik hiç değiştirilmeden tekrar çalıştırıldığında da geçti. Sonuç: entegre, besleme ve çıkış hattı sağlam; hata #2 TX ucundaki temas ya da takılan bacaktan kaynaklanıyordu. Sürekli gönderim (flood) modunun hatayla ilgisi yok.

## Donanım kurulumu

### STM32F407G-DISC1 ↔ AIEB bağlantıları

| İşlev | STM32 pini | Not |
|---|---|---|
| SPI2 SCK / MISO / MOSI | PB13 / PB14 / PB15 | Mod 0, MSB önce, yaklaşık 1,3 MHz |
| A429_1_CS_N / 2 / 3 | PE7 / PE8 / PE9 | AIEB J1-12 / J1-19 / J1-33 |
| A429_MR (ortak) | PE10 | 2 ms HIGH darbe ile reset |
| R1INT / R2INT girişleri | PE11–PE15, PB11 | Testlerde kullanılmıyor |
| RS422_2 TXD / RXD | PA2 / PA3 | USART2, 115200 baud |
| RS422_3 TXD / RXD | PD8 / PD9 | USART3, 115200 baud |
| LED'ler | PD12–PD15 | Turuncu: kalp atışı (250 ms) |
| GND | GND | Ortak toprak şart |

SN65HVD33 tarafında UART RXD → R (bacak 2), TXD → D (bacak 5).

### AIEB jumper konumları

| Jumper | Konum | Anlamı |
|---|---|---|
| P18 | 1–2 | SPI kaynağı MSS SPI |
| P19 | 2–3 | TMUX1574 anahtarı etkin |
| P21 | 1–2 | HI-3593 saati yerel 4 MHz osilatörden |

Her HI-3593'ün kendi TMUX1574 anahtarı ve kendi P18/P19 jumper'ı vardır. Ayrıntı: [docs/5001-K-AIEB-ConnectorPinSelection_Guncel.docx](docs/5001-K-AIEB-ConnectorPinSelection_Guncel.docx).

### ARINC hat bağlantısı kuralları

- A → A, B → B (TXAOUT → RINxA, TXBOUT → RINxB).
- Bir hatta yalnızca bir verici olmalı. Boşta duran ikinci bir verici de hattı yükler ve genliği alıcı eşiğinin altına düşürür.
- A/B uçlarından biri kopuksa alıcı hiç kelime görmez (belirti: 0/4).

## Depo yapısı

| Yol | İçerik |
|---|---|
| [sf2/](sf2/) | Aynı testlerin SmartFusion2 (M2S090TS kit, MSS Cortex-M3) sürümü: Libero Tcl ile FPGA tasarımı, modüler firmware, kesmeli HI-3593/RS-422 alımı, FPGA ARINC 429 IP core (HI-8596/HI-8591), Ballard USB 429 testleri. Donanımda doğrulanmış baseline (bitstream 6B0EDA7A). Bkz. [sf2/README.md](sf2/README.md) |
| [AIEB_Development_Package/](AIEB_Development_Package/) | sf2 baseline'ından türetilen yeniden kullanılabilir geliştirme paketi (v1.1.0): AIEB HAL ve sade arayüz `BFI_AIEB_HAL_*`, requirements (YAML), CUnit testleri, traceability, LaTeX dokümanlar, CI, release. Bu depoda baseline yolu `sf2/`: `python scripts/ci.py --baseline ../sf2`, `python scripts/import_vendor_platform.py --from-baseline ../sf2`. Bkz. [README](AIEB_Development_Package/README.md), [GUIDE](AIEB_Development_Package/GUIDE.md) |
| [BFI-AIEB-EXAMPLE/](BFI-AIEB-EXAMPLE/) | Paketi alt proje olarak kullanan bağımsız SmartFusion2 uygulaması: tüm kart fonksiyonlarının (HI-3593 ×3, ARINC 429 IP core, RS-422 ×2) örnekleri. Bkz. [README](BFI-AIEB-EXAMPLE/README.md) |
| [firmware/aieb_test/](firmware/aieb_test/) | Asıl test yazılımı (CubeMX + CMake, HAL) |
| [firmware/aieb_test/App/](firmware/aieb_test/App/) | Test kodu; CubeMX yeniden üretse de korunur |
| [firmware/rs422-loopback/](firmware/rs422-loopback/) | RS-422 öz-loopback testinin geçtiği andaki arşiv kopyası |
| [firmware/blink/](firmware/blink/) | Çıplak (HAL'siz) LED blink, araç zinciri denemesi |
| [tools/run-gdb-test.ps1](tools/run-gdb-test.ps1) | GDB test betiklerini çalıştıran PowerShell betiği |
| [tools/gdb/](tools/gdb/) | Hazır GDB test betikleri |
| [docs/STM32_VSCode_Kurulum_Rehberi.md](docs/STM32_VSCode_Kurulum_Rehberi.md) | VS Code kurulum, derleme, yükleme ve debug rehberi |
| [.vscode/](.vscode/) | Derleme/yükleme görevleri ve debug yapılandırması |

### Test kodu modülleri (`firmware/aieb_test/App/`)

| Dosya | Görev | Sonuç değişkeni |
|---|---|---|
| `hi3593.c/.h` | HI-3593 SPI sürücüsü (reset, komut, yazmaç yaz/oku) | — |
| `aieb_test.c/.h` | Tek seferlik SPI yazmaç ve UART çapraz testleri | `g_aieb` |
| `uart_live.c/.h` | Sürekli RS-422 testi (mod 0 = öz, 1 = çapraz) | `g_uart_live` |
| `spi_live.c/.h` | Her 10 ms'de 3 entegrenin TSR'sini okuyan SPI bağlantı izleyicisi | `g_spi_live` |
| `a429_loopback.c/.h` | HI-3593 iç testi (SELFTEST) | `g_a429_lb[3]` |
| `a429_ext.c/.h` | Dış ARINC loopback (bağlantı keşfi, parite, HIZ) ve sürekli gönderim | `g_a429_ext` |

Testler debug sırasında `g_run_aieb_test` değişkenine değer yazılarak tetiklenir:

| Değer | Test |
|---|---|
| 1 | SPI + UART |
| 2 | Yalnızca HI-3593 SPI yazmaç testi |
| 3 | Yalnızca RS-422 UART testi |
| 4 | HI-3593 iç test (üç entegre) |
| 5 | Dış ARINC loopback (`g_a429_ext_expected_links` ile beklenen bağlantı sayısı verilir) |

Sürekli gönderim (ölçüm için): `g_a429_flood_ic` = 1..3 (0 = kapalı), `g_a429_flood_lowspeed` = 1 ise 12,5 kbps.

## Araç zinciri

- STM32CubeMX 6.19 (CMake çıktısı), STM32Cube FW_F4 V1.28.3
- VS Code + ST "STM32Cube for VS Code" eklentisi 3.12.0
- Derleyici: Arm GNU Toolchain 12.2 (sistem PATH'inde)
- ST paketleri `%LOCALAPPDATA%\stm32cube\bundles` altında: `ninja 1.13.2+st.1`, `gnu-gdb-for-stm32 15.3.1+st.1`, `stlink-gdbserver 7.14.0+st.2`, `programmer 2.24.0+st.1`

Kurulumun tamamı için [docs/STM32_VSCode_Kurulum_Rehberi.md](docs/STM32_VSCode_Kurulum_Rehberi.md).

## Derleme ve yükleme

VS Code'da: `Terminal → Run Task → aieb_test: derle` ya da `aieb_test: derle + yükle`. Debug: "AIEB Test: Debug (ST-LINK)".

Komut satırından (`firmware/aieb_test` içinde, ninja PATH'te olmalı):

```powershell
cmake --preset Debug
cmake --build --preset Debug
& "$env:LOCALAPPDATA\stm32cube\bundles\programmer\2.24.0+st.1\bin\STM32_Programmer_CLI.exe" -c port=SWD mode=UR -w build\Debug\aieb_test.elf -v -rst
```

## Testleri komut satırından çalıştırma

```powershell
powershell -File tools\run-gdb-test.ps1 tools\gdb\pair_test.gdb
```

| Betik | Ne yapar |
|---|---|
| [tools/gdb/pair_test.gdb](tools/gdb/pair_test.gdb) | SPI sağlığı, ardından tek bir TX → RX bağlantısını iki hızda 5'er kez dener (şu an #2 TX → #3 RX2) |
| [tools/gdb/ext_loopback.gdb](tools/gdb/ext_loopback.gdb) | SPI sağlığı, tekil denemeler ve tam dış loopback testi ×3 |
| [tools/gdb/tx_focus_flood.gdb](tools/gdb/tx_focus_flood.gdb) | #2 iç testi, #2 TX denemeleri, sonunda #2'de sürekli gönderimi açık bırakır (osiloskop/multimetre ölçümü için) |
| [tools/gdb/static_levels.gdb](tools/gdb/static_levels.gdb) | SPI pinlerini sabit seviyeye çeker (multimetreyle hat takibi için) |

Betiklerdeki `pair` makrosu: `pair <TX entegresi> <alıcı entegresi> <0=RX1 | 1=RX2> <0=yüksek | 1=düşük hız>`; entegre numaraları 0 tabanlıdır (#1 = 0). Sonuç `$cnt` (4 üzerinden alınan kelime). Farklı bir bağlantıyı denemek için betikteki `pair` satırlarını değiştirmek yeterlidir.

Durdurmadan canlı okuma (ör. sayaçlar):

```powershell
STM32_Programmer_CLI -c port=SWD mode=HOTPLUG -r32 <adres> 4
```

Değişken adresleri `arm-none-eabi-nm build\Debug\aieb_test.elf` ile bulunur.

## Dikkat edilecekler (öğrenilen dersler)

- **GDB'yi `--attach` + `interrupt` ile kullanmayın.** Toplu (batch) modda oturumu bozuyor ve tüm SPI okumalarının 0x00 dönmesine yol açarak sahte "SPI ölü" sonucu üretiyor. Her zaman reset akışını kullanın: `monitor reset` → `break UartLive_Poll` → `continue` → `finish` → `delete`.
- **Her testten önce SPI sağlığına bakın.** Üç entegrede de TSR, MISO pull-up ve pull-down ile `01 / 01` okunmalı. Jumper kabloları kolay gevşiyor; SPI bozukken alınan ARINC sonuçları geçersizdir.
- **ACLK bölücü 0x04 olmalı.** AIEB yerel osilatörü 4 MHz; bölücü 0x00 kalırsa bit hızı 4 kat olur.
- **İç testte RX2, gönderilen verinin tümleyenini alır** (HI-3593 veri sayfası); beklenen değerler buna göre hesaplanır.
- **SPI birimi ilk aktarımdan önce etkinleştirilmeli** (`HI3593_HardwareReset` içinde yapılıyor); yoksa ilk aktarımda SCK'da parazit oluşur ve ilk okuma 0xFF döner.
- **HI-3593 SPI bayt sırası:** [0] = bit 32..25, [1] = 24..17, [2] = 16..9, [3] = etiket.
- **Bağlantı keşfi iki hızda yapılır.** Bir alıcı yüksek ya da düşük hızda kelime görüyorsa o vericiye bağlı sayılır; eksik bağlantının "geçti" sayılmaması için `g_a429_ext_expected_links` verilmelidir.
- `deviceName` debug yapılandırmasında `STM32F407VG` olmalı (`STM32F407VGTx` "No matching device" hatası verir).
- ST-LINK "FAIL.TXT" ile sürükle-bırak yüklemeyi reddederse CubeProgrammer CLI kullanın.

## HI-3593 hızlı başvuru

| İşlem | Op-kod |
|---|---|
| Ana reset (yazılım) | 0x04 |
| TX kontrol yazmacı yaz / oku | 0x08 / 0x84 |
| TX FIFO'ya kelime yaz (4 bayt) | 0x0C |
| RX1 / RX2 kontrol yaz | 0x10 / 0x24 |
| RX1 / RX2 kontrol oku | 0x94 / 0xB4 |
| RX1 / RX2 durum oku | 0x90 / 0xB0 |
| RX1 / RX2 FIFO oku (4 bayt) | 0xA0 / 0xC0 |
| ACLK bölücü yaz / oku | 0x38 / 0xD4 |
| Gönderimi başlat | 0x40 |
| TX durum oku (TSR) | 0x80 |

TX kontrol bitleri: HIZ = 7, TFLIP = 6, TMODE = 5, SELFTEST = 4, ODDEVEN = 3, TPARITY = 2, RATE = 0 (1 = düşük hız).
RX kontrol bitleri: RFLIP = 7, SD9 = 6, SD10 = 5, SDON = 4, PARITY = 3, LABREC = 2, PLON = 1, RATE = 0.
Durum yazmaçlarında bit 0 = FIFO boş; boş ve sağlıklı durumda TSR = 0x01.
