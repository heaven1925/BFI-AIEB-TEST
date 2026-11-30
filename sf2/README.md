# BFI-AIEB SF2 Test

BFI-AIEB kartının SmartFusion2 (M2S090TS Security Evaluation Kit) ile doğrulama testleri. STM32 ile yapılan testlerin ([BFI-AIEB-TEST](../README.md)) SmartFusion2 MSS (Cortex-M3) karşılığı burada geliştirilecek: MSS SPI ile HI-3593, MSS UART ile RS-422.

Son güncelleme: 30.11.2026. Şu anki durum: kitte AIEB FPGA tasarımı (`aieb_top`) yüklü; modüler test yazılımı (`aieb_test`) çalışıyor. Kart üzerinde kablosuz doğrulanabilen her şey geçti (bkz. [Son test sonuçları](#son-test-sonuçları)); HI-3593 ve RS-422 testleri AIEB bağlanınca çalıştırılacak. Yapılanların kronolojik kaydı: [docs/OTURUM_GECMISI.md](docs/OTURUM_GECMISI.md).

## Hızlı başlangıç

1. Kartı USB ile bağlayın (FlashPro5 yerleşik), gücü açın.
2. VS Code'da bu klasörü (`BFI-AIEB-SF2-TEST`) ya da üst klasörü (`BFI-AIEB-TestWS`) açın; ikisinde de aynı görevler ve debug ayarı vardır (bkz. [VS Code'da hangi klasör açık](#vs-codeda-hangi-klasör-açık)).
3. `Ctrl+Shift+B` → derler.
4. `Terminal → Run Task → SF2: yukle ve calistir (eSRAM, debug'siz)` → karta yükler ve çalıştırır.
5. `Terminal → Run Task → SF2: seri konsol (MMUART_1)` → çıktıyı gösterir (`[MMUART1] blink 12  t=6008 ms`).
6. `F5` → derler, yükler, `main()` başında durur.

Komut satırından aynı işler (PowerShell; betikler hangi klasörden çağrılırsa çağrılsın çalışır):

```powershell
scripts\run.ps1         # üst klasörden: BFI-AIEB-SF2-TEST\scripts\run.ps1
scripts\serial.ps1
```

"Betik çalıştırma devre dışı" hatası alınırsa: `powershell -ExecutionPolicy Bypass -File scripts\run.ps1`.

### VS Code'da hangi klasör açık

VS Code yalnızca **açılan klasörün** `.vscode/` ayarlarını okur. Asıl ayarlar bu projenin `.vscode/` klasöründedir. Üst klasör (`BFI-AIEB-TestWS`) açıkken de çalışması için `scripts\vscode-sync.ps1` bunların bir kopyasını, yolları düzelterek `BFI-AIEB-TestWS/.vscode/` altına üretir.

- `tasks.json`, `launch.json` ya da `c_cpp_properties.json` değiştiyse: değişikliği **bu projedeki** dosyada yapın, sonra `scripts\vscode-sync.ps1` (ya da `Run Task → SF2: .vscode ayarlarini ust klasore kopyala`) çalıştırın. Üst klasördeki kopyalar elle düzenlenmez.
- Uygulama seçimi (`"sf2.app"`) açık olan klasörün `settings.json` dosyasından okunur; üst klasör açıkken `BFI-AIEB-TestWS/.vscode/settings.json` içindekini değiştirin.

## Kartta bulunan tasarım

30.11.2026'dan beri kitte bu projenin FPGA tasarımı yüklü: `aieb_top`, silicon signature `6B0DDA4B` (programlamadan sonra `scripts\fpga.ps1 info` ile karttan okunup `build\fpga\latest\build_info.json` ile karşılaştırıldı). İçeriği: [FPGA tasarımı](#fpga-tasarımı-libero-soc). Yerine yazılan eski tasarım `bfi_lpddr_top`'tu (checksum `0ADF`, imzasız); kaynağı bu depoda yok.

eNVM'ye dokunulmadı: karttaki eski uygulama (yedeği `backup/envm-2026-11-30.bin`, depoya konmaz) açılışta yeni FPGA tasarımıyla çalışır. Geliştirme eSRAM'e yükleyerek yapılır.

İlk yoklamada (eski tasarımla, `scripts\probe.ps1`, ham çıktı [documents/kart-yoklama-2026-11-30.txt](documents/kart-yoklama-2026-11-30.txt)) bulunan ve hâlâ geçerli olanlar:

| Bulgu | Değer |
|---|---|
| Aygıt | M2S090, JTAG IDCODE `0x2F8071CF`; Cortex-M3 r2p1 |
| İşlemci saati | ~100 MHz; `sys_config`: M3 / APB0 / APB1 / FIC_0 = 100 MHz (dahili 50 MHz RC'den) |
| MMUART_1 | Konsol: FlashPro5 **D kanalı** (bu bilgisayarda COM19), 115200 8N1 |
| MMUART_0 | FlashPro5 portlarının hiçbirinde çıktı yok |
| Watchdog | Kapalı |

COM port numaraları bilgisayara göre değişir; `scripts\serial.ps1` portu FlashPro5'in kanal harfinden bulur (`-Scan` ile tüm kanallar). Aynı anda yalnızca bir program portu açabilir: `test.ps1` çalışmadan önce açık seri terminalleri kapatın.

### LED'ler hakkında

Kit LED'leri (LED0–7: E1, F4, F3, G7, H7, J6, H6, H5) yalnızca fabric pinleridir; MSS GPIO 0–7'ye FPGA tasarımında bağlandı. Aktif düşüktür; `board_leds()` bunu çözer (bit = 1 → yanar). `blink` ikili sayaç gösterir; `aieb_test`'te LED0 kalp atışı, LED6 = tüm testler geçti, LED7 = hata var.

## Klasör yapısı

| Yol | İçerik |
|---|---|
| [firmware/Makefile](firmware/Makefile) | Derleme kuralları (`APP`, `MEM` ile seçilir) |
| [firmware/platform/](firmware/platform/) | CMSIS, HAL, MSS sürücüleri, `sys_config`. Libero "Export Firmware" çıktısıyla aynı düzen |
| [firmware/lib/](firmware/lib/) | Platformdan bağımsız kütüphaneler: `io` arayüzleri, `hi3593` sürücüsü, `console`, `testkit` |
| [firmware/port/sf2/](firmware/port/sf2/) | `io` arayüzlerinin SmartFusion2 karşılıkları (MSS SPI/GPIO/UART, CoreUARTapb, SysTick) |
| [firmware/board/aieb_sf2/](firmware/board/aieb_sf2/) | Kart + FPGA tasarımı: hangi cihaz hangi SPI/CS/UART'ta (`board.h`) |
| [firmware/tests/](firmware/tests/) | Test senaryoları (taşınabilir); `tests/sf2/` SF2'ye özgü olanlar |
| [firmware/apps/](firmware/apps/) | Uygulamalar; her klasör bir uygulama (`blink`, `aieb_test`) |
| [scripts/](scripts/) | Derleme, yükleme, yoklama betikleri |
| [build/](build/) | Derleme çıktıları: `build/<uygulama>-<bellek>/<uygulama>.elf`, `.map`, `.lst` |
| [backup/](backup/) | eNVM yedekleri (`envm-2026-11-30.bin`: karttaki özgün uygulama) |
| [documents/](documents/) | Kit dokümanları, kart yoklama çıktısı, GitHub örnek tasarımları |
| [.vscode/](.vscode/) | Görevler, debug ayarı, IntelliSense yolları (asıl kopya; üst klasördeki `.vscode` bundan üretilir) |
| [libero/](libero/) | FPGA tasarımı: Tcl betikleri, pin haritası (CSV), Libero dokümanları; `libero/work/` üretilen proje |

`documents/M2S090-Security-Eval-Kit/` GitHub'dan klonlandı. Bu repo Cortex-M3/MSS için değil, **RISC-V soft işlemci** tasarımları içindir (Libero projeleri ve hazır `.stp` programlama dosyaları). MSS çalışmasında doğrudan kullanılmaz; kart için örnek Libero projesi ve pin kısıtları kaynağı olarak işe yarar. MSS için asıl örnek SoftConsole ile gelir: `C:\Microchip\SoftConsole-v2021.1\extras\workspace.examples\smartfusion2-cortex-m3-blinky`.

## Betikler

| Betik | Ne yapar | Kartta denendi mi |
|---|---|---|
| `scripts\build.ps1 [-App ad] [-Mem esram\|envm] [-Clean]` | Derler | Evet |
| `scripts\run.ps1 [-App ad] [-NoBuild]` | Derler, eSRAM'e yükler, çalıştırır | Evet |
| `scripts\serial.ps1 [-Port COMx] [-Seconds n] [-Scan]` | Seri portu dinler | Evet |
| `scripts\fpga.ps1 cores\|create\|build\|all\|info\|program\|firmware\|gui` | FPGA tasarımı (bkz. "FPGA tasarımı") | Evet |
| `scripts\test.ps1 [-NoBuild]` | AIEB testlerini derler, yükler, sonucu konsoldan okur (bkz. "AIEB testleri") | Evet |
| `scripts\probe.ps1 [-Reset] [-Save dosya]` | Karta bağlanır, MSS durumunu döker, işlemci saatini ölçer (yalnızca okur) | Evet |
| `scripts\reset.ps1` | Kartı resetler; eNVM'deki uygulama baştan başlar | Evet |
| `scripts\envm-backup.ps1` | eNVM'nin tamamını dosyaya yedekler (~3 dk) | Evet (aynı komut elle çalıştırıldı) |
| `scripts\flash-envm.ps1 [-App ad]` | eNVM'ye kalıcı yazar; onay sorar | **Hayır** |
| `scripts\vscode-sync.ps1` | `.vscode` ayarlarını üst klasöre (`BFI-AIEB-TestWS/.vscode`) üretir | Evet |
| `python scripts\dev\f5-check.py [--workspace ..]` | F5 akışını VS Code'un debug adaptörüyle, arayüz olmadan sınar (Python 3 gerekir) | Evet |

Ortak ayarlar (SoftConsole yolu, aygıt adı) [scripts/env.ps1](scripts/env.ps1) içindedir. SoftConsole başka bir yere kuruluysa `SC_INSTALL_DIR` ortam değişkenini ayarlayın; `.vscode/launch.json` ve `.vscode/c_cpp_properties.json` içindeki `C:/Microchip/SoftConsole-v2021.1` yollarını da güncelleyin.

## eSRAM ve eNVM

- **eSRAM (varsayılan):** program debugger ile RAM'e yüklenir. Hızlıdır, eNVM'ye dokunmaz. Kart resetlenince ya da gücü kesilince gider ve eNVM'deki uygulama geri gelir. Sınır: kod + veri + yığın toplam 64 KB.
- **eNVM:** kalıcıdır, kart açılışta bu programı çalıştırır. Karttaki mevcut uygulamanın üzerine yazar. `flash-envm.ps1` SoftConsole'un kullandığı yolla (GDB `load`, OpenOCD eNVM sürücüsü) yazar; ancak karttaki özgün uygulamayı bozmamak için henüz denenmedi. Özgün içeriğin yedeği `backup/envm-2026-11-30.bin` dosyasındadır; geri yükleme betiği yoktur, gerektiğinde yazılacak.

## Debug (VS Code)

`F5` → "SF2: Debug (eSRAM, FlashPro5)". Microsoft C/C++ eklentisi (`cppdbg`) SoftConsole'un OpenOCD ve GDB'sini kullanır; ek eklenti gerekmez. Sırasıyla: derleme → OpenOCD başlar → kart resetlenir → program eSRAM'e yüklenir → `main()` başında durur. Oturum kapatılınca program kartta çalışmaya devam eder.

**Doğrulama durumu (30.11.2026):** akış, VS Code'un F5'te çalıştırdığı debug adaptörü (`OpenDebugAD7.exe`) doğrudan başlatılıp `launch.json` ona aynen verilerek kartta sınandı; hem bu klasörün hem üst klasörün ayarıyla 9/9 adım geçti: yükleme, `main()` başında durma, breakpoint'te iki kez durma ve `g_blink_count` okuma, yerel değişkenler, tek adım (F10), çalışırken duraklatma (F6), kapatma. Sınanmayan tek kısım VS Code arayüzünün kendisidir (F5 tuşu, `preLaunchTask` ile derleme, `${config:sf2.app}` açılımı). `launch.json` değiştirildiğinde aynı sınama yeniden çalıştırılabilir: `Run Task → SF2: F5 akisini sina`.

`"stopAtEntry"` bilerek `false`: uzak hedefte `true` olunca `main()` yerine başlangıç kodunda (`startup_m2sxxx.S`, `_start`) duruyor. `main()` başında durmayı `tbreak main` satırı sağlar.

Notlar:

- Aynı anda yalnızca bir OpenOCD FlashPro'yu kullanabilir. Debug oturumu açıkken `run.ps1`, `probe.ps1` gibi betikler "Calisan bir openocd var" diyerek durur.
- FlashPro Express ya da Libero programlayıcısı açıksa OpenOCD bağlanamaz.
- eSRAM'de yazılım breakpoint'i kullanılır, sayı sınırı yoktur. eNVM'de çalışan kodda en çok 6 donanım breakpoint'i vardır.

## Yeni uygulama ekleme

1. `firmware/apps/<ad>/main.c` oluşturun (`blink` kopyalanabilir). `platform/`, `lib/`, `port/sf2/` ve `board/aieb_sf2/` otomatik derlenir. Başka klasör gerekiyorsa `apps/<ad>/app.mk` içinde `APP_DIRS += ...` yazın (örnek: [apps/aieb_test/app.mk](firmware/apps/aieb_test/app.mk)).
2. VS Code'da açık olan klasörün `.vscode/settings.json` dosyasında `"sf2.app": "<ad>"` yapın (üst klasör açıksa `BFI-AIEB-TestWS/.vscode/settings.json`). Derleme, yükleme ve F5 artık bu uygulamayı kullanır.
3. Yeni bir MSS sürücüsü gerekiyorsa `firmware/platform/drivers/<sürücü>/` altına koyun; Makefile `drivers/*/*.c` dosyalarını kendisi bulur.

Şu an bulunan sürücüler: `mss_uart`, `mss_gpio`, `mss_timer`, `mss_spi`, `CoreUARTapb`.

## Yazılım mimarisi

Kod katmanlıdır; her katman yalnızca altındakileri kullanır:

```
apps/<uygulama>        main.c: board_init() + ne yapılacağı (sade)
   │
tests/                 test senaryoları: yalnızca lib/ arayüzlerini ve fikstürleri bilir
   │                   (tests/sf2/: MSS SPI iç loopback gibi SF2'ye özgü olanlar)
board/aieb_sf2/        "kompozisyon kökü": hangi HI-3593 hangi SPI + CS'de, hangi UART hangi
   │                   RS-422 kanalı, saat/baud ayarları. Dışarıya yalnızca soyut nesne verir.
port/sf2/              lib/io arayüzlerinin SF2 karşılıkları (MSS sürücüleri üzerinde ince katman)
   │
lib/                   platformdan bağımsız: io (pin, spi, serial, time), ringbuf, a429, hi3593,
   │                   console, testkit
platform/              Libero çıktısı: CMSIS, MSS/Core sürücüleri, sys_config (elle değiştirilmez)
```

| Kütüphane | Ne yapar |
|---|---|
| `lib/io` | Soyut arayüzler: `io_pin_t`, `io_spi_bus_t`/`io_spi_dev_t` (isteğe bağlı veri yolu kilidi), `io_serial_t` (bloklamaz), `io_time_*` |
| `lib/ringbuf` | Halka tampon: tek üretici/tek tüketici, kilitsiz (kesme ↔ ana döngü), eleman boyutu serbest, bayt toplu işlemleri |
| `lib/a429` | ARINC 429 kelimesi: etiket (sekizlik, hatta ters bit sırası), SDI, veri (19 bit), SSM, tek parite, BNR (işaretli), BCD |
| `lib/hi3593` | HI-3593 sürücüsü (op-code, yazmaç, TX/RX) ve `hi3593_rxq`: RxINT kesmesinde entegre FIFO'su → kuyruk |
| `lib/console` | Seri port üzerinde metin ve küçük `printf` |
| `lib/testkit` | Test çatısı: GEÇTİ / HATA / ATLANDI, özet |

### Kesmeli alım

- **HI-3593:** R1INT/R2INT pinlerinin yükselen kenarı MSS GPIO kesmesi üretir (`sf2_gpio_irq_attach`). Kesmede `hi3593_rxq_service()` entegrenin FIFO'su boşalana kadar okur ve kelimeleri kuyruğa koyar; uygulama `hi3593_rxq_pop()` ile alır. Kart: `board_a429_rx_irq(i, true)`, `board_a429_rxq(i, HI3593_RX1)`.
  - SPI veri yolu kesmeden de kullanıldığı için her SPI işlemi (CS etkin → pasif) kesmeler kapalıyken yapılır. Kilit, `io_spi_bus_ops_t.lock` olarak tanımlıdır. 1.56 MHz'de 5 baytlık işlem yaklaşık 40 µs sürer.
  - Kenar kaçsa bile veri kaybolmaz: bir sonraki kesmede FIFO'nun tamamı okunur.
- **RS-422 (CoreUARTapb):** FPGA'da kesme hatları ayrı ayrı bağlıdır: RX = `RXRDY | PARITY_ERR | OVERFLOW | FRAMING_ERR`, TX = `TXRDY`.
  - RX kesmesi donanım FIFO'sunu 1024 baytlık halka tampona boşaltır.
  - `write()` 512 baytlık TX tamponuna yazar ve TX kesmesini açar; kesme donanım FIFO'sunu doldurur, tampon boşalınca kendini kapatır. TXRDY boşta hep 1 olduğu için TX kesmesi yalnızca gönderilecek veri varken açıktır.
  - Uygulama aynı `io_serial_t` arayüzünü kullanır. Varsayılan çalışma biçimi kesmelidir; `board_rs422_set_mode(ch, BOARD_IO_POLL)` ile yoklamalıya dönülür.

- **`lib/` başka projede değişmeden kullanılabilir.** Örneğin HI-3593 sürücüsü yalnızca `io_spi_dev_t` (SPI veri yolu + CS pini) ister; STM32'de kullanmak için o MCU'nun `port/` katmanında `io_spi_bus_t`, `io_pin_t` ve `io_time_*` yazmak yeterlidir.
- Arayüzler C'de "işlem tablosu + bağlam" yapısıdır (`ops` + `ctx`); dinamik bellek yoktur, tüm nesneler statiktir.
- Seri port arayüzü bloklamaz; bu sayede tek döngüde birden çok kanal aynı anda sürülür (RS-422 çapraz testi).
- Donanım bilgisi (pin, adres, baud, SPI hızı) yalnızca `board/aieb_sf2/` içindedir; `aieb_pins.h` FPGA pin haritasının (CSV) yazılımdaki karşılığıdır.
- `console_printf` küçük, kendine ait bir biçimlendiricidir (`%d %u %x %X %c %s`, genişlik, `0`/`-`); tüm tamsayıları 32 bit okur, newlib `printf` ve heap kullanmaz.

## AIEB testleri

`firmware/apps/aieb_test`: açılışta tüm testler bir kez çalışır, sonuç MMUART_1 konsoluna yazılır. Konsoldan tekrar: `a` hepsi, `s` SPI, `h` HI-3593, `r` RS-422. LED0 kalp atışı; LED6 = hepsi geçti, LED7 = hata var.

```powershell
scripts\test.ps1          # derle + eSRAM'e yükle + çıktıyı özet satırına kadar göster
```

VS Code: `Run Task → AIEB: testleri calistir`. Gerektirdiği FPGA tasarımı: `libero/` (bu README'deki "FPGA tasarımı").

| Grup | Test | Doğruladığı | Gereken bağlantı |
|---|---|---|---|
| Kütüphaneler | ringbuf, a429_word | Halka tampon (dolma, sarma, indeks taşması), ARINC kelime alanları, parite, BNR, BCD | Yok |
| MSS SPI | İç loopback | MSS SPI_1 birimi + sürücü: SPI_1 ana ↔ SPI_0 bağımlı, MSS içinde (`SYSREG->LOOPBACK_CR`). 4 SPI modu × 3 hız (6.25 MHz, 1.56 MHz, 390 kHz), iki yönde veri | Yok |
| MSS SPI | MOSI-MISO köprüsü | SPI_1'in FPGA üzerinden J38'e giden yolu | J38-2 ↔ J38-3 köprüsü; yoksa ATLANDI |
| HI-3593 #1..#3 | Varlık | TSR = 0x01 okunuyor mu (MISO, CS, besleme) | AIEB, J38 + J1 |
| HI-3593 #1..#3 | Yazmaçlar + CS yalıtımı | TCR/RX1CR/RX2CR/FLAGINT/ACLKDIV yaz-oku; bir entegreye yazılan diğerlerinde görünmemeli | AIEB |
| HI-3593 #1..#3 | İç loopback (SELFTEST) | Verici → RX1 (düz) ve RX2 (ters), 8 kelime yüksek hız, parite, düşük hız; ACLK bölenini ölçülen kelime süresinden doğrular | AIEB (hatta veri çıkmaz) |
| HI-3593 #1..#3 | Kesmeli alım | SELFTEST ile 8 kelime; RxINT kesmesi FIFO'yu kuyruğa boşaltmalı (kesme sayısı > 0, iki alıcıda 8/8 doğru, taşma yok) | AIEB |
| CoreUARTapb | Varlık | FPGA'daki UART'lar APB'de mi, kesirli baud ve TX FIFO var mı (doğru bitstream yüklü mü) | Yok |
| CoreUARTapb | Kesme hatları | NVIC bekleme bitleriyle: boşta TX hattı (TXRDY) 1, RX hattı 0 olmalı; `MSS_INT_F2M` bağlantısını doğrular | Yok |
| RS-422 | Hat testi (kesmeli 115200, kesmeli 921600, yoklamalı 115200) | Gönderen kanalın verisinin hangi alıcıya gittiğini kendisi bulur (öz loopback ya da çapraz), sonra her yolda 50 çerçeve × 16 baytı bayt bayt doğrular; parite/çerçeve/taşma hatalarını sayar | AIEB'de SN65 Y-A/Z-B köprüsü ya da iki kanal arası kablo. AIEB'siz: J1-55 ↔ J1-56 (kanal 2 TTL), J1-60 ↔ J1-62 (kanal 3 TTL) |

Bağlantısı olmayan testler HATA verir (RS-422, HI-3593) ya da ATLANDI sayılır (MOSI-MISO köprüsü); çıktıda nedeni ve olası arıza noktası yazar.

### Son test sonuçları

30.11.2026, FPGA imzası `6B0DDA4B`, **AIEB kartı bağlı değil**. Günlük: `build\_log\test-20261130-232527.log`.

| Test | Sonuç |
|---|---|
| ringbuf, a429_word | GEÇTİ |
| MSS SPI_1 iç loopback | GEÇTİ: 4 mod × 3 hız, 768 çerçeve, iki yönde hatasız |
| MOSI-MISO köprüsü (J38) | ATLANDI (köprü takılı değil) |
| CoreUARTapb RS422_2 / RS422_3 varlık | GEÇTİ: APB yazmaçları, kesirli baud (115200 → 115207, 921600 → 925925), TX FIFO |
| CoreUARTapb kesme hatları | GEÇTİ: FabricIrq0/1 (RX) = 0, FabricIrq2/3 (TX) = 1 |
| HI-3593 #1–#3 varlık | HATA: MISO 0xFF (AIEB bağlı değil); diğer HI-3593 testleri ATLANDI |
| RS-422 hatları (kesmeli 115200 / 921600, yoklamalı 115200) | HATA: hiçbir alıcıya veri gelmedi (AIEB ya da köprü yok) |

Özet: 7 geçti, 9 hata, 10 atlandı. Hataların hepsi AIEB'nin bağlı olmamasından. Kesmeli HI-3593 ve RS-422 alım yollarının (kesme → halka tampon) kendisi ancak AIEB ya da TTL köprüsüyle (J1-55 ↔ J1-56, J1-60 ↔ J1-62) sınanabilir; kablosuz sınanabilen kısmı (FPGA kesme hatları, NVIC bağlantısı) geçti.

## FPGA tasarımı (Libero SoC)

FPGA tasarımı Libero arayüzünde elle değil, **Tcl betikleriyle** kurulur. Proje her zaman sıfırdan üretilir; sürüm kontrolüne yalnızca betikler ve pin haritası girer. `libero/work/` üretilen projedir (`.gitignore`'da).

| Dosya | İçerik |
|---|---|
| [libero/pins/aieb_sf2_pins.csv](libero/pins/aieb_sf2_pins.csv) | **Tek doğruluk kaynağı**: port, paket pini, yön, I/O standardı, pull, bank, konnektör, MSS kaynağı. PDC ve üst SmartDesign bağlantıları buradan üretilir |
| [libero/scripts/create_project.tcl](libero/scripts/create_project.tcl) | Proje + System Builder (MSS, saat, reset, FIC_0) + üst SmartDesign + PDC + SDC |
| [libero/scripts/build.tcl](libero/scripts/build.tcl) | Sentez → yerleşim → zamanlama → pin raporu → bitstream (`.stp`) → firmware aktarımı |
| [libero/scripts/program.tcl](libero/scripts/program.tcl) | FlashPro5 ile `PROGRAM`, `VERIFY`, `DEVICE_INFO` |
| [libero/scripts/check_pins.py](libero/scripts/check_pins.py) | CSV'yi AIEB pin belgesiyle ve Libero pin raporuyla karşılaştırır |
| [libero/scripts/download_cores.tcl](libero/scripts/download_cores.tcl) | Gerekli IP çekirdeklerini ve firmware sürücülerini vault'a indirir |

Komutlar (VS Code'da `Run Task → FPGA: ...` olarak da var):

```powershell
scripts\fpga.ps1 cores      # yeni bilgisayarda bir kez: IP + sürücüleri Libero vault'una indirir
scripts\fpga.ps1 create     # projeyi sıfırdan oluşturur (~20 s)
scripts\fpga.ps1 build      # derler + pin denetimi (~3 dk); çıktı: build\fpga\latest\
scripts\fpga.ps1 info       # karttaki FPGA tasarımını okur (yazmaz)
scripts\fpga.ps1 program    # bitstream'i karta yazar (onay sorar)
scripts\fpga.ps1 firmware   # yalnızca firmware aktarımı -> build\fpga\firmware
scripts\fpga.ps1 gui        # projeyi Libero arayüzünde açar (incelemek için)
```

Lisans: `LM_LICENSE_FILE` bu oturumda tanımlı değilse betik kullanıcının kalıcı ortam değişkeninden alır.

### Tasarımın içeriği

- **Saat:** dahili 50 MHz RC → M3, APB0/1 ve FIC_0 100 MHz (karttaki eski tasarımla aynı, `sys_config` değişmedi).
- **MMUART_1:** ayrılmış pinler H19/G18 → FlashPro5 D kanalı (konsol, değişmedi).
- **MSS SPI_1 → HI-3593:** fabric üzerinden M21/L21/M22 (J38-1/2/3). IO modu yerine fabric seçildi: IO modunda SPI_1'in SS0 çıkışı, SWITCH1 butonunun bağlı olduğu L20'ye çıkıyor ve butona basılınca çıkış GND'ye kısa devre oluyordu. SS0 hiçbir pine bağlı değil; CS'ler GPIO ile sürülür.
- **MSS GPIO (fabric üzerinden):**

  | GPIO | Sinyal | Pin | Reset değeri |
  |---|---|---|---|
  | 0–7 | LED0–7 (aktif düşük) | E1 F4 F3 G7 H7 J6 H6 H5 | 1 (sönük) |
  | 8, 9, 10 | A429 CS_N #1/#2/#3 | AB17 W16 W15 (J1-12/19/33) | 1 (seçili değil) |
  | 15 | A429 IRQ_COMMON (yedek), giriş | AB15 (J1-1) | – |
  | 16 | A429 MR (aktif yüksek) | AA15 (J1-3) | 0 |
  | 17–22 | R1INT/R2INT #1, #2, #3, giriş | AA17 AB18 Y17 W17 C22 B22 | – |

  Bu cihazda her GPIO fabric'e çıkamıyor; Libero ile tek tek sınandı: A yolu 0–11, 14–16; B yolu 17–22, 24–31; 12 ve 13 çıkış olamaz (SPI_1 ile çakışır); 23 hiç çıkamaz. Reset değerleri 8'li gruplar hâlinde ayarlanır; CS_N'ler bu yüzden 8–10'da, MR 16'da.
- **RS-422 kanal 2/3:** iki CoreUARTapb 5.2.2, üst SmartDesign'da: `0x50000000` → D1/B1 (J1-55/56), `0x50001000` → D3/D4 (J1-60/62).
  - Baud yazılımdan ayarlanır.
  - TX/RX FIFO açık: kesmeli çalışmada da tampon payı sağlar; FIFO'suz çekirdekte tek bayt tampon vardır.
  - Kesirli baud açık (1/8 adım, `CTRL3` yazmacı): 100 MHz'de 921600 baud tamsayı bölenle %3 hatalı, kesirle %0.5.
- **FIC_0 ve kesmeler:** System Builder "doğrudan FIC" modunda; FIC_0'ın AHB-Lite ana arayüzü ve `MSS_INT_F2M[15:0]` dışarıda.
  - Zincir: FIC_0 → COREAHBTOAPB3 → CoreAPB3 (yuva 0, 1) → UART'lar.
  - Kesmeler: `MSS_INT_F2M[0]` = RS422_2 RX, `[1]` = RS422_3 RX, `[2]` = RS422_2 TX, `[3]` = RS422_3 TX (NVIC `FabricIrq0..3`).
  - Neden: SB, kendi içindeki CoreUARTapb'nin kesmesini `RXRDY | TXRDY | hatalar` olarak OR'luyor ve bu değiştirilemiyor. TXRDY boşta hep 1 olduğundan bu kesme kullanılamaz.
- **HI-8596 TX0IN/TX1IN (×2):** sabit 0 (G6 F5 E5 D5). AIEB pin belgesi açılışta LOW istiyor; kart üzerindeki pull-down'a güvenmek yerine açıkça sürülüyor. A429 IP çekirdeği gelince bunlar onun çıkışları olacak.
- Kullanılmayan AIEB pinleri (PL SPI, HI-8591 çıkışları, SLP, ACLK) bu tasarımda bağlı değil.
- I/O: tümü LVCMOS33; Bank 2, 3, 5, 8 = 3.3 V (kit kılavuzu Tablo 6). Girişlerde zayıf pull: RXD ve MISO yukarı, kesmeler aşağı (AIEB takılı değilken boşta kalmasın diye).

### Doğrulama

`fpga.ps1 build` her derlemede şunları yapar; biri başarısızsa derleme başarısız sayılır:

- Libero pin raporu ↔ CSV: her port için pin, bank, I/O standardı, yön, pull ve sabitlenmiş olma.
- Zamanlama: tüm köşe durumlarında setup/hold karşılanmalı (rapor: `build\fpga\latest\reports\`).
- Bitstream'e benzersiz bir **silicon signature** (JTAG USERCODE) yazılır: `build\fpga\latest\build_info.json`. Programlamadan sonra `fpga.ps1 info` karttaki değeri gösterir; aynı olmalıdır.

CSV'nin AIEB belgesiyle tutarlılığı ayrıca denetlenebilir:

```powershell
python libero\scripts\check_pins.py --csv libero\pins\aieb_sf2_pins.csv --doc ..\BFI-AIEB-TEST\docs\5001-K-AIEB-ConnectorPinSelection_Guncel.docx
```

AIEB belgesindeki "Net" sütunu (örneğin D1 için `MSIO72PB7`) bu kartın aygıtıyla uyuşmuyor; Libero aynı pinler için kit kılavuzundaki adları veriyor (`MSIO142PB8`). Paket pinleri, konnektör pinleri ve bank tablosu ise doğru; tasarım paket pinlerine göre yapıldı.

### Firmware tarafı

- [firmware/board/aieb_sf2/aieb_pins.h](firmware/board/aieb_sf2/aieb_pins.h): GPIO numaraları, maskeler, CoreUARTapb adresleri. CSV değişirse güncellenmelidir.
- `board_init()` GPIO'yu güvenli durumda başlatır (LED sönük, CS_N=1, MR=0; önce değer, sonra yön); `board_leds()` LED yazarken CS/MR'ye dokunmaz.
- Sürücüler: `mss_spi` (Microchip SmartFusion2_MSS_SPI_Driver 2.1.103, vault paketinden; Libero firmware aktarımı fabric modundaki SPI_1 için sürücüyü vermiyor) ve `CoreUARTapb` (firmware aktarımından). Örnek: [documents/examples/SF2_GNU_SPI_master_slave_loopback](documents/examples/SF2_GNU_SPI_master_slave_loopback).
- Tasarım değişince: `scripts\fpga.ps1 firmware` → `build\fpga\firmware\firmware\` ile `firmware\platform\` karşılaştırılır; saat değiştiyse `sys_config` mutlaka kopyalanır.

### Libero batch modu notları

Libero 2025.2'yi Tcl ile kullanırken karşılaşılan, belgelerde açık olmayan davranışlar:

- Bir projede yalnızca bir MSS olabilir; MSS üretimi başarısız olursa `<sb>_MSS.v` hiç oluşmaz.
- `create_and_configure_core` tüm parametreleri **tek** `-params {A:x B:y ...}` listesinde ister. Birden çok `-params` verilirse yalnızca sonuncusu uygulanır, hata da vermez. `sb_configure_core` ise birden çok `-params` kabul eder. `create_project.tcl`, üretilen çekirdekte değerlerin uygulandığını ayrıca denetler.
- CoreAHBLite'ın AHB arayüz bağlantıları batch modda "Parameter 'to' is missing" hatası verir; FIC_0 köprüye sinyal düzeyinde bağlandı.
- Dilim pinleri (`X:SIG[0:0]`) `sd_connect_pins` içinde tırnaklı verilmeli (`{"A:x" "B:y[0:0]"}`); tek pinli komutlarda (`sd_connect_pins_to_constant`) tırnaksız.
- Veri yolu arayüzüne (BIF) ait bir pin `sd_mark_pins_unused` ile işaretlenemez; boş bırakılır.
- `export_component_to_tcl`, `-file` verilmezse `C:\` köküne yazar.
- Firmware dışa aktarımı, fabric modundaki MSS SPI için `mss_spi` sürücüsünü vermez (vault paketinden alındı).
- Kabuğun çalışma klasörü `libero/work` içindeyse `fpga.ps1 create` projeyi silemez ("permission denied").

## Araç zinciri

Tamamı SoftConsole v2021.1 kurulumundan gelir (`C:\Microchip\SoftConsole-v2021.1`); ayrıca kurulum yapılmadı.

| Araç | Sürüm |
|---|---|
| arm-none-eabi-gcc | 9.2.1 |
| arm-none-eabi-gdb | 8.3 |
| OpenOCD (Microchip derlemesi) | 0.10.0+dev |
| GNU Make | 4.2.1 |
| FlashPro sürücüleri | v12.2 (`C:\Microsemi\FlashProDrivers_v12.2`) |
| Libero SoC | 2025.2 (`C:\Microchip\Libero_SoC_2025.2`), vault `C:\Microchip\Common\vault`, lisans sunucusu `LM_LICENSE_FILE` |

Derleme bayrakları SoftConsole'un ürettiği makefile ile aynıdır (`-mcpu=cortex-m3 -mthumb -O0 -g3`, `--specs=nano.specs`).
