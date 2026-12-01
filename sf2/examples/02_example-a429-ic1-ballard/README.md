# Example 02: ARINC 429, HI-3593 #1 ↔ Ballard USB 429

## Özet

AIEB üzerindeki **HI-3593 #1** ile Ballard USB 429 (UA1420) arasında çift yönlü ARINC 429 haberleşmesi yapan firmware örneği. Her iki uç da aynı üç işi yapar:

- **Beacon:** periyodik word gönderir.
- **Receive:** gelen word'leri decode edip ekrana yazar.
- **Echo:** gelen word'leri geri gönderir.

Kart tarafı bu proje ve SoftConsole'da, Ballard tarafı `tools/ballard/ballard_a429_terminal.py` ile normal bir terminalde çalışır. FPGA bitstream değişmez (`aieb_top`).

| | Değer |
|---|---|
| Device | HI-3593 #1, board index 0, PL SPI #1 (CORESPI) |
| Speed | 100 kbit/s (high, varsayılan) / 12,5 kbit/s (low) |
| Console | MSS MMUART_1 → FlashPro5 → **COM19**, 115200 8N1 |
| Memory | eSRAM'e yüklenir; eNVM'e yazılmaz |

[Example 03](../03_example-a429-ic2-ballard/README.md) (#2) ve [Example 04](../04_example-a429-ic3-ballard/README.md) (#3) ile aynı application'dır; tek fark `src/main.c`'deki `IC1` sabitidir. Ortak modüller `firmware/lib/a429link/` altındadır.

## Amaç

- HI-3593 #1'in **TX path**'ini (TXAOUT/TXBOUT) ve iki **RX path**'ini (RIN1 → RX1, RIN2 → RX2) bağımsız bir ARINC 429 test cihazıyla doğrulamak.
- **Label** bit order, **SDI / data / SSM** alanları ve **parity**'nin `lib/a429` ile birebir uyduğunu göstermek (TFLIP = RFLIP = 0).
- Breakpoint ve Expressions ile incelenebilen, SoftConsole'da debug edilebilir bir başlangıç noktası sağlamak.

## Wiring (UA1420)

| Ballard (HD44) | Yön | AIEB, HI-3593 #1 |
|---|---|---|
| CH12 TX+ / TX− (31 / 32) | → | RIN1A / RIN1B (RX1) |
| CH13 TX+ / TX− (33 / 34) | → | RIN2A / RIN2B (RX2) |
| CH00 RX+ / RX− (2 / 17) | ← | TXAOUT / TXBOUT (TX) |
| GND (1, 14 ya da 29) | — | AIEB GND |

- Yön çaprazdır (TX → RX), polarity çaprazlanmaz (+ → +, − → −).
- HI-3593'ün tek transmitter'ı var; kartın bütün TX trafiği Ballard CH00'a gelir.
- Ballard channel'ları her IC için aynıdır; yalnızca kablonun AIEB ucu taşınır.

## Çalıştırma

### 1. Firmware: SoftConsole

1. FlashPro5'i kullanan başka bir debug session (VS Code, `scripts\*.ps1`, başka bir örnek) açıksa kapatın.
2. **File → Import… → General → Existing Projects into Workspace**, root directory olarak `examples\02_example-a429-ic1-ballard` seçin.
3. **"Copy projects into workspace" işaretli olmasın.** Proje `../../firmware` yolunu kullanır.
4. Projeye sağ tıklayıp **Build Project**. Build sonunda `Debug/a429_ic1_ballard.elf` oluşur.
5. **Run → Debug Configurations… → GDB OpenOCD Debugging → `02_example-a429-ic1-ballard Debug` → Debug.** Program `main`'de durur; **Resume (F8)**.
6. Console'u açın:
   - **Window → Show View → Other… → Terminal**.
   - **Open a Terminal → Serial Terminal**: COM19, 115200, 8, None, 1.
   - Terminale tıklayıp `c` tuşuna basın.

### 2. Ballard: terminal

```powershell
cd C:\Users\dell\Desktop\BFI-AIEB-TestWS\BFI-AIEB-SF2-TEST
python tools\ballard\ballard_a429_terminal.py --ic 1
```

Ballard'ı aynı anda tek bir program açabilir (`BTITST64.EXE`, test script'leri). Bu terminal COM portu kullanmaz, SoftConsole ile çakışmaz.

### 3. Console key'leri (iki tarafta aynı harfler)

| Key | Kart (COM19) | Ballard terminal |
|---|---|---|
| `h` / `l` | Speed high / low | TX speed high / low (RX auto-speed) |
| `b` | Beacon on/off | CH12 beacon on/off |
| `2` | – | CH13 beacon on/off |
| `e` | Echo on/off | Echo on/off |
| `v` | TX satırları on/off | TX satırları on/off |
| `q` | Quiet (satır yazma) | Quiet |
| `s` / `c` | Counter'lar / config | Counter'lar / config |
| `t` / `r` | TFLIP / RFLIP toggle | – |
| `x`, Esc | – | Çıkış |

Speed değiştirirken iki tarafa da aynı key'e basın. Kart yalnızca ayarlı speed'de alır.

## Test

### A. Manuel test (SoftConsole + Ballard terminal)

| Adım | Yapılan | Beklenen |
|---|---|---|
| 1 | Kartta `c` | `-- config: IC1 speed=high TFLIP=0 RFLIP=0 beacon=on echo=on quiet=off tx_lines=on --` |
| 2 | Ballard terminali başlat | Kartta `RX1 … echo`, `RX2 … echo` ve `RX1 … own` satırları akmaya başlar |
| 3 | Ballard'da `s` (birkaç saniye arayla iki kez) | `errors=0`, `gaps=0`; `own-ch12` ve `own-ch13` artıyor |
| 4 | Kartta `s` | `fifo_full=0 spi_err=0`, `parity err 0`, `dropped=0`; `rx1`, `rx2`, `echoed` artıyor |
| 5 | İki tarafta `l`, sonra `s` | Aynı sonuçlar 12,5 kbit/s'de; Ballard satırlarında `ls` |

**Kart console'u (COM19):**

```
Example 02: ARINC 429 HI-3593 #1 <-> Ballard USB 429
TX  W=E002E581 L=201 SDI=1 D=000B9 SSM=3 P=ok beacon    <- kartın beacon'ı TXAOUT/TXBOUT'tan çıktı
RX1 W=E00001A2 L=105 SDI=1 D=00000 SSM=3 P=ok echo      <- Ballard CH12 → RX1, geri gönderildi
RX2 W=...      L=106 SDI=2 D=00000 SSM=3 P=ok echo      <- Ballard CH13 → RX2, geri gönderildi
RX1 W=E002E581 L=201 SDI=1 D=000B9 SSM=3 P=ok own       <- kartın kendi word'ü Ballard echo'suyla döndü
```

**Ballard terminali:**

```
    0.101 CH12 TX hs W=E00001A2 L=105 SDI=1 D=00000 SSM=3 P=ok beacon
    0.169 CH00 RX hs W=E002E581 L=201 SDI=1 D=000B9 SSM=3 P=ok echo
    0.263 CH00 RX hs W=600005A2 L=105 SDI=1 D=00001 SSM=3 P=ok own-ch12    <- CH12 → RX1 → TX path OK
    0.264 CH00 RX hs W=...      L=106 SDI=2 D=00001 SSM=3 P=ok own-ch13    <- CH13 → RX2 → TX path OK
```

- **Counter label'ları:** kartta 201, Ballard'da CH12 için 105, CH13 için 106. Her frame'de bir artar.
- **Echo kuralı:** her taraf kendi beacon label'ını taşıyan word'ü geri göndermez (`own`). Bu yüzden iki echo aynı anda açıkken ping-pong oluşmaz.

### B. Otomatik test

SoftConsole debug session'ı ve COM19 terminali kapalıyken:

```powershell
python tools\ballard\aieb_a429_link_test.py --ic 1
```

Script örneği eSRAM'e yükler, Ballard'ı sürer ve kart console'unu okur. İki speed'de şunları sınar:

- HI-3593 TX → Ballard;
- Ballard CH12 → RX1 ve CH13 → RX2;
- echo round trip;
- parity error injection;
- own-label echo kuralı.

Beklenen çıktı:

```
== 100 kbit/s ==
  [PASS] HI-3593 #1 TX -> Ballard CH0 @ 100 kbit/s: 48 words, 0 receiver errors
  [PASS]   label 201 counter increments by one per frame (12 frames, no loss)
  [PASS] Ballard CH12 -> HI-3593 #1 RX1 @ 100 kbit/s: 648D15A2 label 105 SDI 1 data 12345 SSM 3 parity ok decoded 5x
  [PASS] Ballard CH13 -> HI-3593 #1 RX2 @ 100 kbit/s: 648D15A2 label 105 SDI 1 data 12345 SSM 3 parity ok decoded 5x
  ...
== Parity error detection (100 kbit/s) ==
  [PASS] parity error injection: 5/5 words reported P=BAD by the firmware
...
== SUMMARY: PASSED (0 failure(s)) ==
```

Exit code 0 = PASS.

### Hata durumunda

| Belirti | Olası neden |
|---|---|
| Kartta hiç `RX1`/`RX2` yok | Ballard terminali çalışmıyor, speed farklı (`h`/`l`), RIN kablosu ya da GND |
| Yalnızca `RX2` yok | CH13 → RIN2A/RIN2B bağlantısı; Ballard'da CH13 beacon kapalı (`2`) |
| Ballard'da `L=201` yok | TXAOUT/TXBOUT → CH00 kablosu ya da GND |
| `P=BAD` ya da `ERR(...)` | Polarity ters (+/−), speed farkı |
| `-- ERROR: HI-3593 #1 configuration failed` | SPI erişimi: P18 = 2-3 (PL SPI), kartın beslemesi, FPGA bitstream |

## Dosyalar

| Dosya | Görev |
|---|---|
| `src/main.c` | Örneğe özel tek dosya: IC1 config, console key'leri, word yazdırma, echo kararı (`echo_word()`) |
| `firmware/lib/a429link/` | Ortak modüller: `a429_tx` (TX FIFO'ya yazma), `a429_beacon` (periyodik tablo, counter), `a429_monitor` (RX queue → parity check → callback) |
| `Makefile`, `.project`, `.cproject`, `02_example-a429-ic1-ballard Debug.launch` | SoftConsole Makefile projesi ve debug ayarı |

Debug için breakpoint olarak `on_word()` ya da `echo_word()` uygun. Expressions'a `g_tx`, `g_beacon`, `g_mon`, `g_echo` eklenebilir.

## Son sonuç

- **01.12.2026, `aieb_a429_link_test.py`:** 38/38 PASS.
  - TX ve RX1, 100 ve 12,5 kbit/s'de doğru; counter kaybı yok, echo doğru.
  - Parity error yakalandı, own-label kuralı çalıştı.
  - Bu sonuç CH13 → RX2 testi eklenmeden önce alındı.
- **Terminal testi:** iki tarafta beacon ve echo açıkken 5 s; error yok, gap yok, ping-pong yok.
- **Bekleyen:** CH13 → RX2 yolu kartta henüz denenmedi.
