# Örnek uygulamalar

## Özet
Dört örnek AIEB kartının tüm fonksiyonlarını gösterir: SPI ARINC 429 (HI-3593), PL ARINC 429 (FPGA IP core), RS-422 ve bunların birlikte kullanımı. Her örnek yalnızca sade uygulama arayüzünü (`#include "bfi_aieb_hal.h"`, `BFI_AIEB_HAL_*` fonksiyonları) kullanır ve 30–60 satırdır. Donanım ayrıntıları modülün içindedir: backend seçimi, kanal konfigürasyonu, kelime formatı, parity, receiver senkronizasyonu ve satır tamponlama.

## Amaç
Uygulama kodunun iskeleti her örnekte aynıdır:
```c
#include "bfi_aieb_hal.h"

int main(void)
{
    BFI_AIEB_Timer t = BFI_AIEB_HAL_TimerStart(500u);
    BFI_A429_Msg msg;

    if (!BFI_AIEB_HAL_Init(NULL)) {                          /* tüm kanallar açılır */
        BFI_AIEB_HAL_Halt("initialisation failed");
    }
    for (;;) {
        if (BFI_AIEB_HAL_TimerExpired(&t)) {
            BFI_AIEB_HAL_A429_Send(BFI_A429_TX_PL1, 0310u, 1234u);
        }
        if (BFI_AIEB_HAL_A429_Receive(BFI_A429_RX_PL1, &msg)) {
            BFI_AIEB_HAL_A429_Print("RX", &msg);
        }
    }
}
```
Tam özellikli API (`aieb_hal.h`: label filtresi, gap, kanal bazında konfigürasyon, status yapıları) ileri kullanım için değişmeden duruyor.

| Örnek | Kaynak | Gösterdiği | Konfigürasyon (`-D...`) |
|---|---|---|---|
| spi_a429 | `spi_a429/main.c` | HI-3593 #1 500 ms'de bir label 310 gönderir; RX1 aynı kelimeyi, RX2 complement'ini alır | `EXAMPLE_INTERNAL_LOOPBACK=1` (varsayılan) |
| pl_a429 | `pl_a429/main.c` | IP core TX1 label 201, TX2 label 221 (200 ms); RX1/RX2 alır; 10 s'de bir `PrintStatus` | `EXAMPLE_INTERNAL_LOOPBACK=1`, `EXAMPLE_ECHO=0` |
| pl_a429_echo | `pl_a429/main.c` | Dış hat: alınan yabancı kelimeleri aynı kanaldan geri gönderir (Ballard testi) | `EXAMPLE_INTERNAL_LOOPBACK=0`, `EXAMPLE_ECHO=1` |
| rs422 | `rs422/main.c` | İki RS-422 kanalına saniyede bir satır gönderir; gelen satırları yazar | varsayılan konfigürasyon (`Init(NULL)`, 115200 baud) |
| integrated | `integrated/main.c` | SPI label 205 → PL label 206 gateway; saniyede bir rapor console'a ve RS422_2'ye; LED 0 yanıp söner | — |

## Wiring
- **spi_a429, pl_a429, integrated:** bağlantı gerekmez (internal loopback).
- **rs422:** karşı taraf (USB-RS422 adaptörü) ya da CH2↔CH3 çapraz kablo. Kablo yoksa örnek çalışır ama gelen satır olmaz.
- **pl_a429_echo:** Ballard USB 429. Bağlantı tablosu GUIDE bölüm 8.3'te.

## Çalıştırma
Komutlar paket kökünde çalıştırılır.
```
cmake --preset target-sf2 && cmake --build --preset target-sf2
python scripts/hw_run.py --gdb-log --seconds 6 --elf build/target-sf2/examples/example_<ad>.elf --log <log>
```
`--gdb-log` console çıktısını RAM'den okur, bu yüzden COM portu başka bir programda açık olabilir. Program yalnızca eSRAM'e yüklenir. FPGA programlanmaz, eNVM'e yazılmaz.

## Test
Dört örneği kartta sırayla çalıştırıp çıktılarını kontrol eden komut:
```
python tests/hardware/host/examples_check.py            # TC-0430..0434 -> reports/hardware/examples.json
```
`python scripts/ci.py --with-hw` bu kontrolü de çalıştırır. Örneklerin yalnızca `bfi_aieb_hal.h` kullandığını `scripts/ci.py` adım `inspect` kontrol eder (TC-0611).

## Hata durumunda
- **Init başarısız olursa** örnek `STOPPED: initialisation failed (AIEB_ERR_...)` yazar ve durur.
- **Bir fonksiyon `false` döndürürse** neden `BFI_AIEB_HAL_LastError()` ile okunur (ör. `AIEB_ERR_FULL`: TX FIFO dolu).
- **Cihaz bulunamazsa** envanterde `NOT DETECTED` görünür; o cihazın kanalları `AIEB_ERR_STATE` döner.
- **Yükleme hatasında:** FlashPro5 başka bir programda (SoftConsole debug oturumu, FlashPro) açık olmamalı.

## Dosyalar
| Dosya | İçerik |
|---|---|
| `*/main.c` | örnek kaynakları |
| `CMakeLists.txt` | örnek hedefleri (`aieb_add_sf2_app` + `bfi_aieb_hal_sf2`) |
| `../include/bfi_aieb_hal.h` | sade uygulama arayüzü |
| `../reports/hardware/examples/*.log` | kartta alınan gerçek çıktılar |

## Son sonuç
02.12.2026, sürüm 1.1.0, baseline bitstream 6B0EDA7A, kartta:

| Örnek | Sonuç |
|---|---|
| spi_a429 (TC-0430) | RX1 = TX, RX2 = complement, parity ok |
| pl_a429 (TC-0431) | RX1/RX2 kendi label'ları, ardışık sayaç, status çıktısı var |
| integrated (TC-0432) | `GW sent=N forwarded=N arrived=N` |
| rs422 (TC-0433) | iki kanal 115200 baud'da açık (veri yolu testi TC-0413 kablo gerektirir) |
| hepsi (TC-0434) | tek açılış banner'ı, 4/4 cihaz mevcut, hata yok |

Ayrıntı: `reports/hardware/examples.json`. Örnek çıktılar: `GUIDE.md` bölüm 12.
