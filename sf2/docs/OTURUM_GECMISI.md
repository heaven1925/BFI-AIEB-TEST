# Oturum geçmişi — BFI-AIEB SF2 Test

Bu belge, projenin Claude Code ile yürütülen çalışma oturumlarında neyin, hangi sırayla ve neden yapıldığını özetler. Güncel kullanım bilgisi için [README.md](../README.md) esastır; burası "nasıl bu noktaya gelindi" kaydıdır.

Tarihler 2026 yılına aittir. Bölüm 1–5: 30.11.2026, bölüm 6: 01.12.2026; hepsi aynı bilgisayarda.

## 1. Başlangıç: depo ve hedef

- `heaven1925/BFI-AIEB-TEST` klonlandı ve incelendi. Depo, AIEB kartını STM32F407 ile doğrulayan yazılımı içerir: 3 × HI-3593 (ARINC 429, SPI2) ve 2 × SN65HVD33 (RS-422, USART2/3). README'deki "Durum" bölümü, testlerin hangi kısmının donanımda geçtiğini gösterir.
- Hedef: aynı doğrulamayı SmartFusion2 M2S090TS Security Evaluation Kit üzerinde, MSS (Cortex-M3) ile yapmak.

## 2. SF2 geliştirme ortamı (SoftConsole + VS Code)

- `BFI-AIEB-SF2-TEST` klasörü oluşturuldu. SoftConsole v2021.1'in derleyici, GDB ve OpenOCD'si VS Code'dan PowerShell betikleriyle kullanılıyor (`scripts\*.ps1`, `.vscode` görevleri, `cppdbg` ile F5).
- Kart yoklandı (`probe.ps1`):
  - M3 saati ~100 MHz.
  - Konsol MMUART_1: FlashPro5 D kanalı (bu bilgisayarda COM19), 115200 bps.
  - eNVM'de bir uygulama var; yedeği `backup/envm-2026-11-30.bin`. Kural: eNVM'ye kullanıcı onayı olmadan yazılmaz, yüklemeler eSRAM'e yapılır.
- Üst klasör (`BFI-AIEB-TestWS`) açıkken de görevlerin ve F5'in çalışması için `vscode-sync.ps1` yazıldı.
- F5 akışı, VS Code'un debug adaptörü arayüzsüz sürülerek sınandı (`scripts/dev/f5-check.py`, 9/9 adım).
- Bulgu: kitin LED'leri yalnızca fabric pinleri. Karttaki eski tasarımla Cortex-M3'ten yakılamazlar; FPGA tasarımı gerekiyordu.

## 3. Libero entegrasyonu ve FPGA tasarımı

Kullanıcı Libero SoC 2025.2'yi kurdu; lisans ağdaki sunucudan alınıyor (`LM_LICENSE_FILE`).

- **Betikli akış:** Libero arayüzü kullanılmıyor. Proje her seferinde Tcl betikleriyle sıfırdan üretiliyor (`libero/scripts/`).
  - Tek doğruluk kaynağı: `libero/pins/aieb_sf2_pins.csv`.
  - Komutlar: `scripts\fpga.ps1 cores | create | build | all | info | program | firmware | gui`.
- **Pin haritası:** CSV, AIEB pin belgesiyle (22/22) ve her derlemede Libero pin raporuyla (30/30) karşılaştırılıyor (`check_pins.py`).
- **Tasarım kararları:**
  - MSS SPI_1 fabric üzerinden J38'e çıkarıldı. IO modunda SPI_1'in SS0 çıkışı SWITCH1 butonunun pinine (L20) gidiyordu ve butona basınca kısa devre olurdu. HI-3593 CS'leri GPIO ile sürülüyor.
  - MSS GPIO: LED0–7, CS_N ×3, MR ve 7 kesme girişi. Bu aygıtta her GPIO fabric'e çıkamıyor; Libero ile tek tek sınanarak uygun numaralar seçildi (A: 0–11, 14–16; B: 17–22, 24–31).
  - Reset değerleri: LED'ler sönük, CS_N = 1, MR = 0.
  - HI-8596 TX girişleri sabit 0 (AIEB belgesi açılışta LOW istiyor).
- **Bitstream imzası:** her derlemeye benzersiz bir silicon signature (JTAG USERCODE) yazılıyor; programlamadan sonra karttan okunup karşılaştırılıyor.
- **Libero batch tuhaflıkları** (README'de de var):
  - Projede tek MSS olabiliyor.
  - `export_component_to_tcl`, `-file` verilmezse `C:\` köküne yazıyor.
  - Firmware dışa aktarımı, fabric modundaki SPI için `mss_spi` sürücüsünü vermiyor. Sürücü vault paketinden alındı (2.1.103).
  - Kabuğun çalışma klasörü `libero/work` içindeyse proje silinemiyor.

## 4. Modüler yazılım mimarisi

Kullanıcının isteği: modüler, tek sorumluluk ilkesine uygun, başka projelerde kullanılabilir kütüphaneler ve sade bir `main`.

- **Katmanlar:**
  - `lib/`: platformdan bağımsız; io arayüzleri, hi3593, console, testkit.
  - `port/sf2/`: MSS ve CoreUARTapb uyarlayıcıları.
  - `board/aieb_sf2/`: hangi cihaz hangi pinde; tek bağlantı noktası.
  - `tests/`: test senaryoları.
  - `apps/`: uygulamalar.
- **Arayüzler:** C'de "işlem tablosu + bağlam" (`ops` + `ctx`) biçiminde. Heap yok.
- **Konsol:** kendi küçük `printf`'imiz var.
- **Testler:** `testkit` ile çalışıyor (GEÇTİ / HATA / ATLANDI); sonuçlar MMUART_1'e yazılıyor. `scripts\test.ps1` seri portu yüklemeden önce açıp özet satırını bekliyor.
- **İlk testler:**
  - MSS SPI iç loopback (SYSREG `LOOPBACK_CR`, SPI_1 ↔ SPI_0).
  - MOSI–MISO köprüsü.
  - HI-3593 varlık, yazmaçlar, CS yalıtımı ve SELFTEST.
  - CoreUARTapb varlık.
  - RS-422 hat keşfi ve çerçeve doğrulaması.
- RS-422 UART'larında FIFO ve kesirli baud açıldı.

## 5. Kesmeli alım, ARINC 429 kelime modülü ve tüm testlerin kartta çalıştırılması

İstek: R1INT/R2INT için GPIO kesmesi, RS-422 için CoreUARTapb kesmesi ve halka tampon; `lib/a429`; belgeleme; tüm testler; git.

- **Sorun:** System Builder, kendi içine eklenen CoreUARTapb'nin kesmesini `RXRDY | TXRDY | hatalar` olarak OR'layıp MSS'e bağlıyor ve bu değiştirilemiyor. TXRDY boşta sürekli 1 olduğu için bu kesme hep aktif kalır ve kesmeli alımda kullanılamaz.
- **Çözüm:** SB "doğrudan FIC" moduna alındı. UART'lar üst SmartDesign'a taşındı. FIC_0 AHB-Lite → COREAHBTOAPB3 → CoreAPB3 → 2 × CoreUARTapb zinciri kuruldu. Kesmeler `MSS_INT_F2M`'ye açıkça bağlandı:
  - [0]/[1]: RS422_2/3 RX (RXRDY + hatalar)
  - [2]/[3]: RS422_2/3 TX (TXRDY; yazılım yalnızca gönderilecek veri varken açar)
- **Bu sırada bulunan Libero tuhaflıkları:**
  - CoreAHBLite'ın AHB arayüz bağlantıları batch modda hata veriyor. Köprü sinyal düzeyinde bağlandı (tek bağımlı: HSEL = 1, HREADY = HREADYOUT).
  - Dilim adları (`X[0:0]`) bağlantı komutlarında tırnaklı verilmeli.
  - `create_and_configure_core`, birden çok `-params` verilirse yalnızca sonuncusunu uyguluyor. İlk derlemede UART'lar FIFO'suz ve kesirsiz çıktı; kartta CoreUARTapb testi bunu yakaladı. Parametreler tek listeye alındı ve betik artık değerlerin uygulandığını denetliyor.
- **Yeni kütüphaneler:**
  - `lib/ringbuf`: kilitsiz, tek üretici/tek tüketici.
  - `lib/a429`: etiket (sekizlik, ters bit sırası), SDI, SSM, veri, tek parite, BNR, BCD.
  - `lib/hi3593/hi3593_rxq`: RxINT kesmesinde FIFO → kuyruk.
  - SPI veri yoluna kilit eklendi; işlem süresince kesmeler kapalı. HI-3593 FIFO'su kesmeden okunduğu için gerekli.
- **Port:** GPIO kesme dağıtıcısı (`sf2_gpio_irq_attach`) ve CoreUARTapb kesmeli modu (RX/TX halka tamponu, aynı `io_serial_t` arayüzü).
- **Yeni testler:**
  - Kütüphane birim testleri.
  - HI-3593 kesmeli alım.
  - CoreUARTapb kesme hatları (NVIC bekleme bitleriyle, kablosuz).
  - RS-422'nin kesmeli ve yoklamalı çalıştırılması.
- **Kart:** FlashPro5'i tutan eski VS Code debug oturumu ve COM19'u tutan seri dinleyici, kullanıcının izniyle kapatıldı. Eski tasarım `bfi_lpddr_top` (checksum 0ADF, imzasız) yerine `aieb_top` yüklendi. Son imza `6B0DDA4B`; karttan okunup doğrulandı.
- **Sonuç** (AIEB bağlı değilken): 7 geçti, 9 hata, 10 atlandı.
  - Geçenler: kütüphaneler, MSS SPI iç loopback (4 mod × 3 hız), CoreUARTapb varlık, kesirli baud ve FIFO, kesme hatları.
  - Hatalar yalnızca AIEB gerektiren HI-3593 ve RS-422 testlerinde.
  - Ayrıntı: README "Son test sonuçları".
- **Git:** proje, `heaven1925/BFI-AIEB-TEST` deposuna `sf2/` klasörü olarak eklendi. Depo herkese açık olduğu için üçüncü taraf PDF'ler, kart çizimi, `libero/documents` ve eNVM yedeği hariç tutuldu.

## 6. AIEB bağlandı; HI-3593'ler PL SPI'ye taşındı (01.12.2026)

- AIEB kite konnektörle bağlandı. Kullanıcı P18'i 2–3 (PL SPI), P19'u 2–3 (anahtar etkin) yaptı; J38 kullanılmayacak, MSS SPI yolu kullanılmayacak.
- **İlk çalıştırma:** iç testler geçti. Üç HI-3593 de `FF FF FF` döndü: tasarım SPI'yi yalnızca J38'den (AIEB'nin MSS SPI yolu) veriyordu; P18 = 2–3 iken entegreler J1'deki PL SPI pinlerine bağlanıyor ve o pinler tasarımda yoktu.
- **FPGA:** üç CORESPI 5.2.104 eklendi (APB yuva 2–4, `0x50002000/3000/4000`); her HI-3593 kendi veri yolunda, AIEB belgesindeki PL SPI pinlerinde. J38 pinleri tasarımdan çıktı; MSS SPI_1 yalnızca iç loopback testi için, pinsiz kaldı.
  - Vault'ta yalnızca CORESPI 3.0.156 vardı; 5.2.104 Libero ile indirildi ve `download_cores.tcl`'e eklendi.
  - Yazmaç haritası ve saat formülü (SCK = PCLK / (2 × (CLK_DIV + 1))) çekirdeğin RTL'inden çıkarıldı. SPI modu ve çerçeve boyu FPGA'da sabit, bölen yazılımdan değişiyor.
  - Pin CSV'si belgeyle 28/28, Libero pin raporuyla 36/36 uyuştu; zamanlama karşılandı. İmza `6B0E79B0` karttan okunup doğrulandı.
- **Yazılım:**
  - Yeni `port/sf2/sf2_corespi`: `io_spi_bus_t` uyarlayıcısı, FIFO'yu boru hattı gibi kullanır.
  - Aktarım kesmeler kapalıyken (kilit altında) çalıştığından zaman aşımı `io_time_us` ile değil yoklama sayısıyla ölçülüyor; SysTick kilit altında ilerlemez.
  - Kart katmanında entegre başına ayrı SPI veri yolu: `board_a429_spi(idx)`. HI-3593 kütüphanesi ve testleri değişmedi.
  - J38'e özgü MOSI–MISO köprü testi (`spi_bus_tests`) kaldırıldı.
  - Yeni CORESPI iç testleri: varlık (yazmaç/FIFO), çerçeve sayımı + boşta MISO, 3 bölende SCK ölçümü.
- **Sonuç:** 28 geçti, 6 hata, 0 atlandı.
  - Geçenler: PL SPI ×3 (9 test), MSS SPI iç loopback, HI-3593 ×3 (varlık, yazmaçlar + CS yalıtımı, SELFTEST, kesmeli alım: RX1/RX2 8/8, altı RxINT hattı kesme üretti), CoreUARTapb.
  - Hatalar: yalnızca RS-422 hat testleri. SN65HVD33'te iç loopback yok; dış bağlantı gerekiyor.

## 7. RS-422 çapraz kablo; RX kesme fırtınası düzeltildi (01.12.2026)

- Kullanıcı iki RS-422 kanalını (AIEB'de kanal 2 ve 3, ikisi de PL UART = CoreUARTapb) TX/RX çapraz bağladı. Bitstream bu kanallar için zaten PL UART kullanıyordu; pinler belgeyle uyumluydu.
- **İlk çalıştırma:** RS-422 dışındaki testler de 2–4 kat yavaşladı, PL SPI SCK ölçümü hata verdi, program sonunda takıldı (özet gelmedi).
  - Neden: FPGA'da RX kesmesi `RXRDY | PARITY_ERR | OVERFLOW | FRAMING_ERR` seviyesiydi. CoreUARTapb RTL'i incelendi: FIFO modunda `FRAMING_ERR` / `PARITY_ERR` RX okununca değil, sonraki karakter gelince temizleniyor.
  - Tek bir çerçeve hatası kesmeyi sürekli 1 tuttu; ISR sürekli yeniden girdi. En düşük numaralı kesme olduğu için TX kesmelerini aç bıraktı ve test takıldı.
  - 30.11'de AIEB bağlı değilken hatta hiç karakter gelmediği için bu durum görülmemişti.
- **Düzeltme:**
  - FPGA: `libero/hdl/uart_rx_irq.v`. RX kesmesi = `RXRDY` + hata bayraklarının yükselen kenarında 16 saatlik darbe; NVIC darbeyi bekleyen olarak tutuyor. İmza `6B0E7F9F`.
  - Yazılım: ISR sadeleşti (boş FIFO'dan sahte okuma kaldırıldı).
  - Testler:
    - Kesme hatları testi önce RX FIFO'yu boşaltıyor.
    - Yeni "RS-422 boşta hat" testi eklendi.
    - Keşif adımı işaret baytlarından kaçının doğru geldiğini yazıyor.
- **Sonuç:** 28 geçti, 7 hata.
  - PL SPI ve HI-3593 yine normal sürelerle geçiyor.
  - RS422_3 → RS422_2 üç çalışma biçiminde 50/50.
  - RS422_3 alıcısı boştayken sürekli `0x00` + çerçeve hatası alıyor, RS422_2 → RS422_3 verisi bozuk.
  - Ters çevrilmiş dalga biçiminin UART simülasyonu kartta okunan baytlarla 6 bayt art arda uyuştu. RS422_2 TX → RS422_3 RX kablosunun Y/Z bacakları ters.

- Kullanıcı tellerin yerini değiştirdi; sonuç bayt bayt aynı kaldı. Sorunun hangi entegrede olduğunu ayırmak için her kanal kendi TX'i kendi RX'ine bağlandı (öz loopback).
- **Öz loopback sonucu: 35 geçti, 0 hata, 0 atlandı.** İki kanal da üç çalışma biçiminde 50/50, boşta hat temiz. İki SN65'in TX ve RX'i ile FPGA UART'ları sağlam; çapraz testteki hata yalnızca kanal 2 TX → kanal 3 RX kablosunda.

- Kullanıcı kanal 2 ↔ kanal 3 çapraz bağlantıyı STM32 testlerindeki gibi yeniden kurdu. **35 geçti, 0 hata**: iki yön de üç çalışma biçiminde 50/50, boşta hat temiz. Pin atamaları değiştirilmedi; aynı FPGA pinleri her iki bağlantıda da çalıştı.

## 8. SoftConsole örneği: RS-422 ↔ MOXA (01.12.2026)

- İstek: MOXA bağlanacak; iki kanaldan sürekli TX yayını ve RX alımı yapan, SoftConsole'da açılıp debug edilebilen bir örnek. Bitstream değişmeyecek.
- `examples/01_example-rs422-moxa`:
  - `rs422_beacon` (yayın), `rs422_monitor` (alım → satır → konsol) ve sade bir `main.c`.
  - SoftConsole Makefile projesi (`.project`, `.cproject`) ve OpenOCD debug ayarı (`.launch`: reset init → eSRAM'e yükle → SP/VTOR → `main`).
- `firmware/Makefile`: `APP_SRC` ve `OUT` desteği. Uygulama kaynağı `apps/` dışında olabiliyor, kütüphaneler kopyalanmıyor. `aieb_test` ve `blink` değişmeden derleniyor.
- Örnek kartta çalıştırıldı: iki kanal da yayın yapıyor, alım satırları ve hata bildirimleri konsola düşüyor.
  - O sırada bağlantı değişmişti (MOXA hazırlığı): RS422_2 kendi yayınını bozuk alıyor, RS422_3 hiçbir şey almıyordu.
  - `aieb_test` de aynı tabloyu gösterdi (yalnızca RS-422 hat testleri hatalı, 29 geçti).
- **SoftConsole:**
  - İlk içe aktarmada proje çalışma alanına kopyalandığı için `../../firmware` bulunamadı. Makefile artık bunu açıklayan bir hata veriyor; kopyalamadan yeniden içe aktarınca derleme ve debug çalıştı.
  - MOXA tarafında portlar önce kapalıydı (`State:CLOSE`) ve arayüzün RS-422'ye alınması gerekiyordu. Ardından iki kanalın yayını MOXA'da göründü.
- **Echo eklendi** (`rs422_echo`): MOXA'dan gönderilen `Atakan ` ve `Dudu ` metinleri ilgili kanallardan geri geldi; uçtan uca doğrulandı.

## 9. Kod tabanı İngilizceye çevrildi (01.12.2026)

- Kullanıcı isteği: kaynak kod ve testlerde Türkçe içerik olmayacak; her şey resmi ve profesyonel İngilizce olacak. Belgeler Türkçe kalıyor.
- **Çevrilenler:** `firmware/` (üretici kodu `platform/` hariç) ve `examples/` içindeki yorumlar ve mesajlar, Libero Tcl betikleri, Verilog, pin CSV'sinin notları, PowerShell / GDB / OpenOCD / Python betikleri, VS Code görev adları.
- **Dosyalar arası sözleşmeler birlikte değişti:**

  | Eski | Yeni |
  |---|---|
  | Test özet satırı `== OZET … BASARISIZ` | `== SUMMARY … FAILED` (`test.ps1`) |
  | `SCRIPT_TAMAM` / `=== ADIM` / `HATA` / `UYARI` | `SCRIPT_DONE` / `=== STEP` / `ERROR` / `WARNING` (`fpga.ps1`) |
  | CSV kaynağı `sabit 0` | `const 0` |
  | GDB çıktısı `yuklendi` / `yazildi` | `loaded` / `written` |
  | `.vscode` görev adları | İngilizce adlar (`launch.json` preLaunchTask) |

- **Doğrulama:**
  - Tüm uygulamalar uyarısız derlendi.
  - `fpga.ps1 all` İngilizce betiklerle baştan sona çalıştı: zamanlama karşılandı, pin 36/36, imza `6B0EA334`, mantık aynı (checksum `6A25`). Kart bu bitstream'le programlandı.
  - Pin belge denetimi 28/28.
  - `aieb_test` İngilizce çıktıyla çalıştı.

## 10. Ballard USB 429 ile ARINC 429 dış hat testi (01.12.2026)

- **Cihaz:** UA1420 (S/N 3216) takıldı. Sürücü kuruluydu, Aygıt Yöneticisi'nde eksik yoktu. BTIDriver Python paketi ve pyserial kuruldu.
- **Ballard öz testi:** `CardTest` 0–3 geçti. İç self-test yolu (CH12/13 → CH0–3, iki hız) ve parite hatası ekleme kusursuz.
- **HI-3593 #1 iç testleri** tekrarlandı: hepsi geçti.
- **Bağlantı:** Ballard CH12 → RIN1A/B, TXAOUT/B → Ballard CH00, GND.
- **Yeni kod:**
  - `hi3593_configure()`: normal çalışma ayarı, kütüphanede.
  - `examples/02_example-a429-ic1-ballard`: yayın, kesmeli alım, echo; SoftConsole projesi.
  - `tools/ballard/`: `a429.py` (`lib/a429` karşılığı), Ballard sarmalayıcısı, öz test, dış hat testi.
  - `run.ps1 -Elf`: başka yerde derlenmiş bir ELF'i yükler.
- **Sonuç: 36/36 geçti.**
  - İki yön, iki hız.
  - Sayaç kaybı yok, echo doğru, parite hatası yakalandı ve geri gönderilmedi.
  - FIFO taşması, SPI hatası ve kuyruk kaybı yok.
- **Etiket bit sırası (açık konuydu) kesinleşti:** `TFLIP = RFLIP = 0` iken HI-3593 SPI kelimesi `lib/a429`'un hat sırası biçimiyle aynı.

## 11. Örnek 02'nin IC1'e göre toparlanması ve Ballard terminali (01.12.2026)

- **İstek:** kart tarafındaki periyodik örnek SoftConsole'da, Ballard tarafı normal bir terminalde çalışsın. Ballard tarafına da RX, TX ve echo eklensin. Örnek HI-3593 #1'e göre toparlansın.
- **Örnek yeniden adlandırıldı:** `examples/02_example-a429-ballard` → `examples/02_example-a429-ic1-ballard` (ELF: `a429_ic1_ballard.elf`).
  - Kodda tek bir `IC1` sabiti var.
  - Açılış mesajı bağlantıyı yazıyor.
  - Echo kararı `echo_word()` içinde, sayaçları `g_echo`'da.
- **Echo kuralı (iki uçta aynı):** kendi yayın etiketini taşıyan kelime geri gönderilmez, `own` olarak yazılır.
  - Kartın etiketleri 201/202/310/001, Ballard'ınki 105/240/377/017.
  - Böylece iki taraf aynı anda echo yaparken sonsuz döngü oluşmaz.
  - Kart tarafında `a429_beacon_has_label()` eklendi.
- **`tools/ballard/ballard_a429_terminal.py`** (yeni):
  - CH12'den periyodik yayın; etiket 105'teki sayaç her gönderilen karede bir artar (`MsgIsAccessed`).
  - CH00'dan alım ve `a429.py` ile çözme.
  - Asenkron listeyle echo.
  - Kart sayacının (201) takibi.
  - Tuşlar kartla aynı.
  - `ballard.py`'ye `async_list`, `send`, `set_skip`, `transmitted` eklendi.
- **Sonuç:**
  - `aieb_a429_link_test.py` 38/38 geçti (yeni: echo kuralı iki kontrol).
  - Terminal, iki uçta yayın ve echo açıkken 5 s: 388 kelime, 0 hata, sayaç kaybı yok, döngü yok.
  - Tuşlar (hız, yayın, echo, sayaç, yardım) kartla denendi.

## 12. TX satırları, RX2 yolu ve HI-3593 #2 örneği (01.12.2026)

- **TX görünürlüğü:** kart konsolu artık her yayın kelimesini `TX  W=… beacon` satırıyla yazıyor (`v` ile aç/kapat). Ballard terminali de gönderdiği kareleri `CH12 TX` / `CH13 TX` satırlarıyla yazıyor.
- **RX2 yolu:** Ballard CH13 → RIN2A/RIN2B bağlandı.
  - Ballard CH13'ten 106 (sayaç), 241, 376, 016 etiketlerini yayınlıyor.
  - Kart RX2'ye geleni de echo'luyor; tek verici, hepsi CH00'a.
  - Dönen kelimeler `own-ch12` / `own-ch13` olarak ayrılıyor.
  - Dış hat testi CH13 → RX2 yolunu da sınıyor.
- **Ortak kod:** `a429_tx`, `a429_beacon`, `a429_monitor` örnek 02'den `firmware/lib/a429link/`'e taşındı. Örneklere özel olan yalnızca `src/main.c`.
- **`examples/03_example-a429-ic2-ballard`:** HI-3593 #2 (kart indeksi 1, PL SPI #2) için aynı uygulama. Ballard kanalları değişmez. `aieb_a429_link_test.py --ic 2`, `ballard_a429_terminal.py --ic 2`.
- **Durum:** üç uygulama uyarısız derlendi. CH13 → RX2 ve #2 kartta henüz denenmedi.
- **`examples/04_example-a429-ic3-ballard`:** HI-3593 #3 (kart indeksi 2, PL SPI #3) için aynı uygulama; araçlarda `--ic 3`. Uyarısız derlendi.
- **README'ler:** dört örneğin README'si aynı yapıda yeniden yazıldı (Özet, Amaç, Wiring, Çalıştırma, Test, beklenen çıktı, Hata durumunda, Dosyalar, Son sonuç). Türkçe; teknik terimler İngilizce.

## 13. FPGA ARINC 429 IP çekirdeği (HI-8596 / HI-8591 yolu) (01.12.2026)

- **IP çekirdeği:** kullanıcının `libero/external/a429_ipcore` klasöründeki VHDL ARINC 429 IP'si (`a429_apb`: APB3, 2 TX + 2 RX, FIFO'lar, etiket filtresi, iç loopback, tek kesme) tasarıma alındı. IP kaynaklarına dokunulmadı.
- **Simülasyon:** IP'nin dört testbench'i QuestaSim'de ALL TESTS PASSED.
- **FPGA:**
  - `libero/hdl/a429_ip_aieb.vhd` sarmalayıcısı: 100 MHz, skaler portlar. APB BIF'li HDL core olarak (`create_hdl_core` + `hdl_core_add_bif`) CoreAPB3 yuva 5'e (`0x50005000`) bağlandı.
  - Kesme `MSS_INT_F2M[4]`.
  - Pin CSV'sine SLP ×2 ve ROUTA/B ×4 eklendi, TX1IN/TX0IN artık IP'den sürülüyor. Belgeyle 34/34 uyumlu.
  - Bitstream: imza `6B0ECEF9`, zamanlama karşılandı (en kötü slack +3,66 ns), pin raporu 42/42.
- **Firmware:**
  - `lib/a429ip` (sürücü + kesmeyle alım kuyruğu), kart katmanında `board_a429ip*()`.
  - `tests/a429ip_tests` (varlık, iç loopback + zamanlama, parite, etiket filtresi, TX FIFO, kesmeyle alım; `aieb_test`'te `i` tuşu).
  - `aieb_test` eSRAM'e sığmadığı için `-Og` ile derleniyor.
  - `lib/a429link` modülleri IP ile de çalışacak şekilde genelleştirildi (`a429_tx_init_hi3593` / `_a429ip`, `a429_monitor_init_hi3593` / `_a429ip`).
- **Örnek:** `examples/05_example-a429ip-ballard`: 2 TX + 2 RX aynı anda; yayın, alım, echo (RXn → TXn); `k` ile iç loopback.
- **Ballard tarafı:** `ballard_a429_terminal.py --ip` (CH00/CH01 alım, echo CH00 → CH12 ve CH01 → CH13, kablo ters uyarısı) ve `aieb_a429ip_link_test.py`.
- **Durum:** her şey derlendi. Kart programlanamadı: JTAG zinciri `FF` döndü, kit kablolama sırasında enerjisizdi. Kartta henüz denenmedi.

## 14. ARINC 429 IP: kartta ilk deneme ve #1/#2 adlandırması (01.12.2026)

- **Programlama:** önce JTAG "No programmer" verdi. Dünden açık Libero GUI kapatılıp USB çıkar-tak yapılınca programlama geçti.
- **aieb_test:** IP alıcısı etkinleştirildikten sonra ilk kelimeden önce 1,5 bit boşluk bekliyor (ARINC senkronu). Testler buna göre düzeltildi; IP testlerinin 6/6'sı geçti. İç loopback zamanlaması 2884 µs (beklenen 2880 µs).
- **Ballard ile:** dört hat iki hızda çalıştı. Ancak kanal 1 ve 2 belgeye göre yer değiştirmiş çıktı: TX1 kelimeleri CH01'e, CH12 kelimeleri RX2'ye geldi.
- **Doğrulama:** ters eşlemeyle bütün TX, RX ve echo kontrolleri geçti; alıcı ve çerçeve hatası, taşma yok. Elektriksel ya da IP hatası yok.
- **Karar (kullanıcı):** bağlantılar doğru; adlandırma kartın fiziksel düzenine göre yapılacak.
  - Pin CSV'sinde TX1/RX1 artık belgedeki CH2 pinlerine (E5 D5 E4 / C1 A2), TX2/RX2 CH1 pinlerine (G6 F5 G5 / B3 B2) bağlı.
  - `doc_signal` sütunu belgedeki adı koruyor; belge denetimi 34/34.

- **Sonuç (bitstream `6B0EDA7A`, checksum `BAB2`, kart programlandı):**
  - `aieb_test`: 35 geçti, 6 hata. IP 6/6; hatalar yalnızca dış kablosu olmayan RS-422 hatlarından.
  - `aieb_a429ip_link_test.py`: **75/75 geçti**. Dört hat aynı anda, iki hız; echo, parite, iç loopback ve sayaçlar doğru.

## Açık konular

- **HI-3593 #2 ve #3 dış hat:** Ballard ile yalnızca #1 sınandı. #2 (örnek 03) ve #3 (örnek 04) hazır, kartta denenecek.
- **Saat kaynağı:** tasarım dahili 50 MHz RC osilatörden çalışıyor. Yüksek baud ve zamanlama doğruluğu için harici osilatör değerlendirilmeli.
- **eNVM:** `flash-envm.ps1` hiç denenmedi (bilinçli olarak).
