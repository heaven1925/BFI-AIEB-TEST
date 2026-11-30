# Oturum geçmişi — BFI-AIEB SF2 Test

Bu belge, projenin Claude Code ile yürütülen çalışma oturumlarında neyin, hangi sırayla ve neden yapıldığını özetler. Güncel kullanım bilgisi için [README.md](../README.md) esastır; burası "nasıl bu noktaya gelindi" kaydıdır.

Tarihler 2026 yılına aittir. Tüm çalışma tek bir günde (30.11.2026) ve tek bilgisayarda yapıldı.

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

## Açık konular

- **AIEB bağlı değilken çalışmayan testler:** HI-3593 (varlık, yazmaçlar, SELFTEST, kesmeli alım) ve RS-422 hat testleri. AIEB bağlanınca `scripts\test.ps1` yeniden çalıştırılmalı. AIEB'deki SPI kaynak jumper'ları (MSS SPI seçimi) kontrol edilmeli.
- **MOSI–MISO köprü testi:** J38-2 ↔ J38-3 köprüsüyle denenmedi.
- **ARINC etiket bit sırası:** `a429_word` modülü ARINC bit sırasını varsayar. HI-3593'ün TFLIP/RFLIP ayarıyla hattaki gerçek sıra bir ARINC cihazı ya da analizörüyle doğrulanmalı; iç loopback bunu göstermez.
- **Saat kaynağı:** tasarım dahili 50 MHz RC osilatörden çalışıyor. Yüksek baud ve zamanlama doğruluğu için harici osilatör değerlendirilmeli.
- **eNVM:** `flash-envm.ps1` hiç denenmedi (bilinçli olarak).
