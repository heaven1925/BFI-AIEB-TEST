# BFI-AIEB-EXAMPLE

## Özet
AIEB kartının tüm fonksiyonlarını tek uygulamada gösteren, SmartFusion2 (M2S090TS) için bağımsız bir proje. Çalışan fonksiyonlar:
- 3 × HI-3593 (SPI üzerinden ARINC 429),
- FPGA'daki ARINC 429 IP core (HI-8596 / HI-8591),
- 2 × RS-422.

AIEB Development Package (`../AIEB_Development_Package`) kopyalanmaz; CMake ile alt proje olarak kullanılır. Kod yalnızca paketin sade arayüzünü kullanır (`bfi_aieb_hal.h`, `BFI_AIEB_HAL_*`). Her fonksiyon kendi küçük dosyasındadır.

## Amaç
Her kart fonksiyonunun nasıl kullanıldığını okunabilir, kopyalanıp uyarlanabilir örneklerle göstermek.

| Dosya | Fonksiyon | Ne yapar |
|---|---|---|
| `src/main.c` | uygulama | `BFI_AIEB_HAL_Init` (kart, tüm kanallar, envanter), demoları döngüde çağırır, 5 s'de bir özet, LED 0 heartbeat |
| `src/demo_spi_a429.c` | HI-3593 #1, #2, #3 | Her cihaz saniyede bir kendi label'ını gönderir: 301, 302, 303 (`A429_Send`). Loopback'te RX1 aynı kelimeyi, RX2 tamamlayıcısını alır (label 076, 075, 074). |
| `src/demo_pl_a429.c` | IP core CH1, CH2 | TX1 label 201 / SDI 1, TX2 label 221 / SDI 2; tam mesaj olarak gönderilir (`A429_SendMsg`). Loopback'te TX1 → RX1, TX2 → RX2. |
| `src/demo_rs422.c` | RS422_2, RS422_3 | Her kanaldan saniyede bir numaralı satır gönderir (`RS422_Printf`), gelen satırları yazar (`RS422_ReadLine`). |
| `src/demos.h` | — | demo fonksiyonları: `Demo_..._Poll()` ve `Demo_..._Report()` |

Her demo aynı kalıbı izler: saniyede bir gönderir, gelen her şeyi yazar, doğru ve beklenmeyen alımları sayar. `Report` fonksiyonu cihaz/kanal başına bir `SUMMARY` satırı yazar.

## Wiring
- **Kart:** M2S090TS-EVAL-KIT + AIEB (P18 = 2-3, P19 = 2-3).
- **FPGA:** baseline bitstream **6B0EDA7A** yüklü olmalı. Bu proje FPGA'yı programlamaz.
- **ARINC 429:** bağlantı gerekmez. Varsayılan `APP_A429_LOOPBACK=1` iç loopback kullanır. Harici hatlar için `cmake --preset sf2 -DCMAKE_C_FLAGS=-DAPP_A429_LOOPBACK=0`; o durumda alıcılar hattan geleni gösterir ve "unexpected" sayacı yabancı label'ları sayar.
- **RS-422:** alım için karşı taraf (USB-RS422 adaptörü) ya da CH2↔CH3 çapraz kablo gerekir. Kablo yoksa kanallar gönderir, alım 0 olur.

## Çalıştırma
Komutlar bu klasörde (`BFI-AIEB-EXAMPLE/`) çalıştırılır. PATH'te CMake ve Ninja olmalı (Visual Studio Build Tools ile gelir); arm-none-eabi-gcc SoftConsole'dan otomatik bulunur.
```
cmake --preset sf2
cmake --build --preset sf2
python scripts/run_on_board.py          # yükle, 11 s çalıştır, SUMMARY satırlarını kontrol et
```
Çıktılar:
- build: `build/sf2/aieb_example.elf` (eSRAM), `.hex`, `.map`;
- konsol logu: `reports/run_gdb.log`.

Yükleme **yalnızca eSRAM'e** yapılır; eNVM'e ve FPGA'ya dokunulmaz. Konsol çıktısı RAM'den GDB ile okunur, bu yüzden COM portu başka programda açık olabilir. Canlı izlemek için MMUART_1 (FlashPro5 kanal D, 115200 8N1) bir terminalle açılabilir.

Paket başka bir yerdeyse: `cmake --preset sf2 -DAIEB_PACKAGE_DIR=<yol>`. Microchip platform dosyaları paket içinde import edilmiş olmalıdır (`python scripts/import_vendor_platform.py`, paket GUIDE bölüm 3).

## Test
`python scripts/run_on_board.py` son `SUMMARY` bloğunu kontrol eder. Çıkış kodu: 0 PASS, 1 FAIL, 2 kurulum hatası.

| Kontrol | Koşul |
|---|---|
| Cihazlar | 4/4 ARINC 429 cihazı `present` |
| HI-3593 #1..#3 | gönderildi > 0; RX1 ok = RX2 ok = gönderilen (uçuşta 1 kelime olabilir); unexpected 0; send failures 0 |
| IP core CH1/CH2 | gönderildi > 0; RX ok = gönderilen (uçuşta 1); unexpected 0; send failures 0 |
| RS422_2/3 | gönderildi > 0, send failures 0. `--rs422-cable` verilirse alınan satır > 0. |

Seçenekler:
- `--seconds N`: çalışma süresi;
- `--no-load`: yalnızca mevcut logu kontrol eder.

Konsol RAM kopyası ilk 8 KB'ı tutar; bu yaklaşık 10 saniyelik çıktıdır.

Beklenen çıktı (kısaltılmış):
```
== AIEB board (AIEB HAL 1.1.0) ==
Devices:
  HI-3593 #1 (SPI): present, 1 TX / 2 RX, internal loopback
  ...
  ARINC 429 IP core (PL): present, 2 TX / 2 RX, internal loopback
  RS422_2: open, 115200 baud (actual 115207), 8N1
  RS422_3: open, 115200 baud (actual 115207), 8N1
ARINC 429: 100 kbit/s
BFI-AIEB-EXAMPLE 0.3.0: HI-3593 x3, ARINC 429 IP core, RS-422 x2 (summary every 5 s)
HI-3593 #1 RX1 W=60000083 L=301 SDI=0 D=00000 SSM=3 P=ok
HI-3593 #1 RX2 W=9FFFFF7C L=076 SDI=3 D=7FFFF SSM=0 P=ok
...
IP core CH1 RX W=60000181 L=201 SDI=1 D=00000 SSM=3 P=ok
IP core CH2 RX W=E0000289 L=221 SDI=2 D=00000 SSM=3 P=ok
...
SUMMARY HI-3593 #1: sent 5, RX1 ok 5, RX2 ok 5, unexpected 0, send failures 0
SUMMARY IP core CH1: sent 5, RX ok 5, unexpected 0, send failures 0
SUMMARY RS422_2: sent 5 lines, received 0 lines, send failures 0
```
Çapraz kablo takılıyken ayrıca `RS422_3 RX: hello from RS422_2, line N` satırları görünür. Kit LED 0 saniyede bir yanıp söner.

## Hata durumunda
| Belirti | Neden |
|---|---|
| Envanterde `NOT DETECTED` | AIEB bağlı değil ya da beslemesi yok, P18 ayarı yanlış (HI-3593); ya da FPGA'da `aieb_top` yüklü değil (IP core). O cihazın demosunda `send failures N - AIEB_ERR_STATE` görünür. |
| `send failures N - AIEB_ERR_FULL` | TX FIFO dolu (hat meşgul ya da çok sık gönderim). |
| `unexpected` > 0 | Yanlış label / SDI ya da parity hatası. Loopback kapalıysa hattaki yabancı kelimeler de burada sayılır. |
| `STOPPED: AIEB initialisation failed (AIEB_ERR_...)` | HAL başlatılamadı. Paket sürümünü kontrol et. |
| `OpenOCD could not connect` | Kart kapalı ya da FlashPro5 başka bir programda (debug oturumu, Libero GUI). |

## Dosyalar
| Dosya | İçerik |
|---|---|
| `CMakeLists.txt` | paketi `add_subdirectory` ile alır, `aieb_add_sf2_app()` ile ELF üretir, `bfi_aieb_hal_sf2` kütüphanesine bağlanır |
| `CMakePresets.json` | `sf2` preset'i (paket toolchain dosyası) |
| `src/main.c`, `src/demo_*.c`, `src/demos.h` | uygulama ve fonksiyon demoları (yukarıdaki tablo) |
| `scripts/run_on_board.py` | kartta çalıştırma ve otomatik kontrol |
| `reports/run_gdb.log` | karttan alınan son çıktı |

## Son sonuç
- **Tarih:** 02.12.2026, sürüm 0.3.0, AIEB Development Package 1.1.0.
- **Kod:** `main.c` 55 satır, demolar 66–89 satır; yalnızca `BFI_AIEB_HAL_*` çağrıları.
- **Build:** paketin strict warning seti ile 0 warning; ELF 19.8 KB text.
- **Kart** (`scripts/run_on_board.py`): **PASS**. 10 s sonunda:
  - HI-3593 #1, #2, #3: her biri 10 gönderim, RX1 10/10, RX2 10/10, unexpected 0;
  - IP core CH1, CH2: her biri 10/10;
  - RS422_2/3: 10'ar satır gönderildi, 0 alındı (kablo takılı değil).
- **RS-422 alım yolu:** kablo olmadığı için bu çalışmada doğrulanmadı. Pakette aynı durum TC-0413 olarak açık.
- **Bitstream:** karttaki tasarım salt okunur DEVICE_INFO ile kontrol edildi: `aieb_top`, signature `6B0EDA7A`, checksum `BAB2`. Değişmedi.
