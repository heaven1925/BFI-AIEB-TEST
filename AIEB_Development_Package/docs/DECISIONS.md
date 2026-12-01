# Mühendislik kararları, varsayımlar, kısıtlar ve sapmalar

Bu kayıt, paketin oluşturulması sırasında alınan kararları ve baseline'dan sapmaları içerir. Tasarım bağlamı AIEB-SDD bölüm 6'dadır.

## Kararlar

| ID | Karar | Gerekçe | Kanıt |
|---|---|---|---|
| D-01 | Doğrulanmış sürücüler (hi3593, a429ip, rxq, ringbuf, a429_word, io) davranışları değişmeden taşındı. Üstlerine `AIEB_HAL` facade'ı ve iki ARINC 429 backend'i (strategy) eklendi. | Donanımda doğrulanmış davranış korunur; yeni katman ince kalır. | Regression TC-0300..0307: register ve SPI dizileri baseline golden trace'leriyle birebir aynı. |
| D-02 | IP core register map'i tek kaynaktan (YAML) üretiliyor; VHDL ve Libero Tcl'e karşı otomatik kontrol ediliyor. | Register tanımlarının tekrarını ve sapmasını önlemek. | TC-0600 (`gen_regmap.py --check`). |
| D-03 | Register erişim seam'i (`aieb_reg.h`) eklendi; production'da düz volatile erişim, host testte model. | Host'ta anlamlı test yapılabilsin, production davranışı değişmesin. | TC-0608, regression testleri. |
| D-04 | **Düzeltme:** baseline'daki `io_delay_ms(n)`, SysTick'in n. artışında döndüğü için en fazla 1 ms erken dönebiliyordu. Artık en az n ms bekliyor. | Donanım stres testinde (TC-0416) düşük hızda ilk kelime kayboldu. Alıcı, etkinleştirmeden sonraki 1,5 bit süresi NULL'u (120 µs) görmeden kelime başladı. | TC-0415 (en kısa 1001 µs), TC-0416 (100/100 PASS). |
| D-05 | **Düzeltme:** `backend(dev, &d)->get_info(d, info)` ifadesinde değerlendirme sırası belirsizdi. | GCC tesadüfen doğru sırayı seçiyordu; MSVC build'i uyardı. | MSVC `/W4 /WX` build'i, TC-0109. |
| D-06 | SPI `tx_open` artık TCR'yi soft reset yapmadan yazıyor. Hız, parity ve SELFTEST, TCR shadow sayesinde birbirinden bağımsız. | Baseline cihazı yalnızca bir kez yapılandırıyordu; HAL ise kanal başına açma/kapama sunuyor. | TC-0122, TC-0130, TC-0401..0405 (donanım). |
| D-07 | Microchip platform dosyaları (CMSIS, HAL, MSS sürücüleri, sys_config) pakete gömülmedi. Script ile import ediliyor ve SHA-256 ile doğrulanıyor. | Dosyalarda redistribution koşulu belirtilmemiş ("All rights reserved"). | `scripts/import_vendor_platform.py`. |
| D-08 | Alıcı parity davranışı backend'ler arasında birleştirilmedi; farklar capability olarak raporlanıyor. | PL backend kelimeyi düşürür, SPI backend bit 32'yi hata bayrağı yapar. Bu donanım farkını gizlemek yanlış olurdu. | TC-0109, TC-0134, TC-0147. |
| D-09 | RS-422 baud aralığı 1200..921600 kabul ediliyor. | Donanımda doğrulananlar 115200 ve 921600; diğer değerler yalnızca divider analiziyle destekleniyor. | TC-0160, TC-0412. |
| D-10 | Coverage analizinde ortaya çıkan, hiç çağrılmayan bir eşleme fonksiyonu kaldırıldı. | Dead code bırakılmaması. | Coverage raporu. |
| D-11 | Markdown dokümanlar Türkçe (teknik terimler İngilizce); formal LaTeX dokümanlar (SRS, FRS, HSI, SDD, STS, TRACE) ve tüm kod İngilizce. | Normatif requirement'lar İngilizce olmalı; kullanıcı tercihi Türkçe doküman. | — |
| D-12 | HW test raporu konsol kopyası olarak RAM'de de tutuluyor ve GDB ile okunuyor (`hw_run.py --gdb-log`). | Konsol portu başka bir programdayken (SoftConsole terminali) testlerin yine çalışabilmesi. | `reports/hardware/*.log`. |
| D-13 | FPGA build'leri "candidate" olarak versiyonlanıyor; baseline bitstream (6B0EDA7A) değişmez artifact olarak korunuyor. Candidate karta programlanmadı. | Donanım regression'ı yapılmadan yeni bitstream doğrulanmış sayılmaz. | `fpga/bitstream/candidates/*/metadata.json`. |
| D-14 | Coverage için gcovr 7.2 sabitlendi. | gcovr 8.8, Python 3.14 üzerinde "maximum recursion depth exceeded" hatası veriyor. | `reports/ci/coverage.log`. |
| D-16 | cppcheck bulguları: bir geçerli bulgu düzeltildi (`sf2_coreuart_probe` const); üç false positive gerekçeli inline suppression ile kapatıldı. CI ayrıştırıcısı cppcheck 2.x biçimine göre düzeltildi ve bilinen hatalı bir dosyayla doğrulandı. | Statik analizin güvenilirliği | `reports/static/STATIC_ANALYSIS_REPORT.md` |
| D-15 | Regression senaryolarında yan etkili çağrılar sıralı hale getirildi. | Argüman değerlendirme sırası derleyiciye bağlı (GCC ile MSVC farklı). Golden trace'ler baseline'dan yeniden üretildi. | GCC ve MSVC'de aynı trace. |
| D-17 | (1.1.0) `AIEB_HAL` üzerine sade uygulama arayüzü `BFI_AIEB_HAL_*` eklendi. Init tek çağrıyla platformu, console'u, HAL'i başlatır ve mevcut cihazların tüm kanallarını açar. Fonksiyonlar `bool` döner; hata nedeni `LastError()` ile alınır. Örnekler yalnızca bu arayüzü kullanır. `aieb_hal_*` API'si değişmedi. | Örnek kodlar sade olmalı; karmaşıklık modülün içinde kalır. Tam API ileri kullanım için korunur. | SW-REQ-0160..0181, TC-0170..0183, TC-0430..0434, TC-0611 |
| D-18 | (1.1.0) Sade arayüz parity'yi yazılımda üretir/kontrol eder (`a429_make`, `a429_parity_ok`); kanal donanım parity'si kapalı açılır. Parity hatalı kelime de teslim edilir, `parity_ok=false` olarak işaretlenir. | İki backend'in farklı receive-parity davranışı (D-08) uygulamaya tek biçimde yansır. | TC-0175, TC-0177 |
| D-19 | (1.1.0) Sade arayüz portable kısım (`bfi_aieb_hal.c`, host'ta test edilir) ve SF2 binding'i (`bfi_aieb_hal_sf2.c`: platform init, console RAM log, LED, Halt) olarak ikiye ayrıldı. Binding donanımda (TC-0434) ve inceleme ile (TC-0611) doğrulanır. | SF2 vendor header'ları host'ta derlenemez. | `reports/coverage`, `reports/hardware/examples.json` |

## Varsayımlar
- Tek uygulama thread'i ve kesme handler'ları vardır. HAL fonksiyonları reentrant değildir.
- FPGA'da baseline tasarımı (`aieb_top`, signature 6B0EDA7A) yüklüdür. Adresler ve kesme hatları bu tasarıma aittir.
- AIEB jumper'ları: P18 = 2-3 (PL SPI), P19 = 2-3.
- HI-8596/HI-8591 #1 ve #2 numaralandırması fiziksel kablolamaya göredir (pin belgesinin tersi; 01.12.2026'da Ballard ile doğrulandı).

## Kısıtlar
- **TC-0413** (RS-422 çapraz loopback) dış kablo gerektirir; bu çalışmada kablo takılı değildi ve test NOT RUN. AIEB-FPGA-REQ-0024 bu yüzden NOT VERIFIED.
- **SF2 port** host'ta derlenemez (vendor header'ları, inline assembly). Yalnızca donanım testleriyle doğrulanır ve host coverage'ına girmez.
- **Sanitizer:** UBSan MSVC'de ve MinGW GCC'de yok; yalnızca ASan (MSVC) çalıştırıldı.
- **Statik analiz:** MSVC `/analyze` SF2 port'unu kapsamaz; port cppcheck ile analiz edilir. MISRA compliance analizi yapılmadı.
- **Araçlar:** tectonic, Doxygen ve cppcheck paket içi `.tools/` altına portable olarak indirildi ve kullanıcı onayıyla çalıştırıldı. Sistem kurulumu yapılmadı.
- **Candidate bitstream'ler** donanımda doğrulanmadı.
- **HI-3593 label memory, priority register'ları ve MSS SPI yolu** bu paketin kapsamı dışında.
