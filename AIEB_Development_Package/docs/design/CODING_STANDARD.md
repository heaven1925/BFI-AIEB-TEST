# Kodlama standardı (AIEB HAL)

Bu standart paketin kendi C kaynaklarına uygulanır: `src/hal`, `src/drivers`, `src/util`, `src/port/sf2`, `include`, `config`, `examples`, `tests`. Vendor kodu (`third_party/microchip`) ve CUnit bu standardın dışındadır.

## Dil ve derleyiciler
- **Dil:** C11 (`-std=c11`), compiler extension yok.
- **Host build:** GCC 8.5 (MinGW) ve MSVC 14.50 (`/W4 /WX /std:c11`).
- **Target build:** arm-none-eabi-gcc 9.2.1 (SoftConsole v2021.1).
- **Warning politikası (üretim kodu):** `-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -Wstrict-prototypes -Wmissing-prototypes -Wcast-qual -Wundef -Wswitch-enum -Wformat=2 -Wnull-dereference -Werror` (`cmake/AiebWarnings.cmake`). Uyarı veren kod merge edilmez.

## İsimlendirme
| Öğe | Kural | Örnek |
|---|---|---|
| Public HAL fonksiyonu | `aieb_hal_<modül>_<işlem>` | `aieb_hal_a429_transmit` |
| Public tip | `aieb_<ad>_t` | `aieb_a429_tx_config_t` |
| Sabit / enum değeri | `AIEB_<MODÜL>_<AD>` | `AIEB_A429_TX_PL1`, `AIEB_ERR_FULL` |
| Sürücü fonksiyonu | `<cihaz>_<işlem>` | `hi3593_tx_load`, `a429ip_rx_enable` |
| Port fonksiyonu | `sf2_<blok>_<işlem>`, `aieb_port_sf2_*` | `sf2_coreuart_set_baud` |
| Dosya içi (static) değişken | `s_` öneki | `s_rx_open` |
| Global değişken | yalnızca test uygulamasında, `g_` öneki | `g_aieb_hw_log` |
| Sade uygulama arayüzü fonksiyonu | `BFI_AIEB_HAL_<Modül>_<İşlem>` (PascalCase) | `BFI_AIEB_HAL_A429_Send`, `BFI_AIEB_HAL_RS422_ReadLine` |
| Sade arayüz tip / enum değeri | `BFI_<Ad>` / `BFI_<MODÜL>_<AD>` | `BFI_A429_Msg`, `BFI_A429_TX_PL1` |

Modül adları `AIEB_HAL_<Module>` biçimindedir (AIEB_HAL_ARINC429, AIEB_HAL_ARINC429_SPI, AIEB_HAL_ARINC429_PL, AIEB_HAL_RS422, AIEB_HAL_Types, AIEB_HAL_Config). Dosya adları küçük harflidir (`aieb_hal_arinc429.c`).

`BFI_AIEB_HAL_*` sade uygulama arayüzüdür (`include/bfi_aieb_hal.h`, `src/simple/`). Bilinçli olarak farklı (PascalCase) isimlendirme kullanır: uygulama kodunda sade arayüz ile tam özellikli `aieb_hal_*` API'si bir bakışta ayırt edilir. Sade arayüz fonksiyonları `bool` döner; hata nedeni `BFI_AIEB_HAL_LastError()` ile alınır. Örnek uygulamalar yalnızca `bfi_aieb_hal.h` içerir ve yalnızca `BFI_AIEB_HAL_*` çağırır (TC-0611 ile otomatik kontrol edilir).

## Kurallar
1. **Tipler:** fixed-width tipler (`uint32_t`, `uint8_t`) kullanılır. Tip dönüşümleri açık yazılır; `-Wconversion` temiz olmalıdır.
2. **Hata yönetimi:** her public fonksiyon `aieb_status_t` döner. Parametreler NULL, aralık ve durum açısından kontrol edilir. Asenkron hatalar sayaçlara yazılır, sessizce yutulmaz.
3. **Bellek:** dinamik bellek (heap) kullanılmaz; tüm buffer'lar statiktir (AIEB-TC-0604 kontrol eder). Recursion kullanılmaz.
4. **Register erişimi:** memory-mapped register'lara yalnızca `AIEB_REG_READ32/WRITE32` (`src/drivers/aieb_reg.h`) ile erişilir. Adres ve bitler yalnızca üretilen `aieb_fpga_map.h`'tan gelir. Elle yazılmış register adresi yasaktır.
5. **volatile:** yalnızca donanım register'larında ve ISR ile ana döngü arasında paylaşılan sayaç/indekslerde kullanılır.
6. **Bekleme döngüleri:** her bekleme süre sınırlıdır (`io_time_ms`/`io_time_us` ile timeout) ya da donanım FIFO derinliğiyle sınırlıdır. Sınırsız bekleme yalnızca uygulamanın `main` sonundaki boş döngüsünde olur.
7. **ISR kuralları:** ISR'ler kısa tutulur. Bloklama ve heap kullanılmaz. Yalnızca `aieb_hal_port.h`'ta ISR olarak belgelenen giriş noktalarından çağrılır.
8. **Değerlendirme sırası:** yan etkili ifadeler (register okuması, fonksiyon çağrısı) aynı ifade içinde birden fazla argümana ya da fonksiyon belirtecine dağıtılmaz (bkz. SDD D-05).
9. **Magic number yok:** sabitler isimlendirilir (`HI3593_TCR_TMODE`, `A429IP_GAP_MIN`, `AIEB_HAL_A429_RXQ_WORDS`).
10. **Dokümantasyon:** her public API'de Doxygen yorumu bulunur: amaç, parametreler, dönüş değerleri, ön/son koşullar, bloklama, ISR uygunluğu ve `@requirement` ID'leri.
11. **Traceability:** her üretim fonksiyonu ilgili requirement'ı `@requirement <ID>` ile, her test fonksiyonu `@test <TC>` ve `@verifies <ID...>` ile işaretlenir.
12. **Dil:** kod, yorumlar, test ve log çıktıları İngilizcedir.

## MISRA C
MISRA C:2012 prensipleri uygulanabildiği ölçüde dikkate alınmıştır: fixed-width tipler, açık dönüşümler, heap ve recursion yokluğu, tek çıkış noktası olmayan ama kısa fonksiyonlar, switch'lerde `default`. **MISRA compliance analizi yapılmamıştır; paket MISRA uyumlu olduğunu iddia etmez.** Bilinen sapmalar:
- erken `return`,
- function-like makrolar (`TK_COUNT`, `A429IP_IRQ_RX_DATA`),
- `<stdatomic.h>` compiler barrier'ı.
