# Example 01: RS-422 ↔ MOXA

## Özet

AIEB'nin iki RS-422 channel'ını (RS422_2 ve RS422_3) bir MOXA USB-RS-422 converter ile kullanan firmware örneği. Her channel aynı üç işi yapar:

- **Beacon:** periyodik bir text satırı gönderir.
- **Receive:** gelen byte'ları satırlara bölüp kartın console'una yazar.
- **Echo:** gelen her byte'ı aynı channel'dan geri gönderir.

FPGA bitstream değişmez (`aieb_top`).

| | Değer |
|---|---|
| UART | CoreUARTapb (FPGA fabric), interrupt-driven, 115200 8N1, flow control yok |
| Transceiver | SN65HVD33 (full-duplex RS-422) |
| Console | MSS MMUART_1 → FlashPro5 → **COM19**, 115200 8N1 |
| Memory | eSRAM'e yüklenir; eNVM'e yazılmaz |

## Amaç

- RS-422 channel'larının TX ve RX path'ini (FPGA UART → SN65 → kablo) bilgisayar tarafındaki standart bir RS-422 port ile doğrulamak.
- Interrupt-driven receive, receiver error (parity / framing / overrun) raporlama ve echo'yu göstermek.
- SoftConsole'da debug edilebilir bir başlangıç noktası sağlamak.

## Wiring (MOXA)

MOXA driver'ında portun interface'ini **RS-422** yapın: Device Manager → Ports → MOXA port → Properties → Port Setting / Interface = RS-422. Varsayılan genelde RS-232'dir.

| MOXA (RS-422) | AIEB channel (SN65HVD33) |
|---|---|
| TxD+ | A (RX+) |
| TxD− | B (RX−) |
| RxD+ | Y (TX+) |
| RxD− | Z (TX−) |
| GND | GND |

- **Polarity tuzağı:** TI A'yı **+** sayar. MOXA ve birçok üretici ise A'yı **−** sayar. Harfe göre değil, **+/−**'ye göre bağlayın.
- UPort 1100 serisinde DB9: 1 = TxD−, 2 = TxD+, 3 = RxD+, 4 = RxD−, 5 = GND. Kendi modelinizin kılavuzundan doğrulayın.
- Tek portlu bir MOXA bir seferde bir channel'a bağlanır; diğer channel beacon'a devam eder.

## Çalıştırma

### 1. Firmware: SoftConsole

1. FlashPro5'i kullanan başka bir debug session (VS Code, `scripts\*.ps1`, başka bir örnek) açıksa kapatın.
2. **File → Import… → General → Existing Projects into Workspace**, root directory olarak `examples\01_example-rs422-moxa` seçin.
3. **"Copy projects into workspace" işaretli olmasın.** Proje `../../firmware` yolunu kullanır.
4. Projeye sağ tıklayıp **Build Project**. Build sonunda `Debug/rs422_moxa.elf` oluşur.
   - `make: not found` görürseniz Window → Preferences → MCU altında iki path'i ayarlayın:
     - *Global Build Tools Path* = `C:\Microchip\SoftConsole-v2021.1\build_tools\bin`
     - *Global Arm Toolchains Paths* = `C:\Microchip\SoftConsole-v2021.1\arm-none-eabi-gcc\bin`
5. **Run → Debug Configurations… → GDB OpenOCD Debugging → `01_example-rs422-moxa Debug` → Debug.** Program `main`'de durur; **Resume (F8)**.

### 2. Terminal'ler

| Terminal | Port | Ayar | Ne görülür |
|---|---|---|---|
| Kart console'u | **COM19** | 115200 8N1 | Kartın aldığı satırlar, counter'lar |
| MOXA | MOXA'nın COM numarası (ör. COM1) | 115200 8N1, flow control **None** (RTS/CTS ve XON/XOFF kapalı) | Kartın beacon'ı ve echo |

- Kart console'u SoftConsole'da açılabilir: **Window → Show View → Other… → Terminal → Open a Terminal → Serial Terminal**. PuTTY ya da Tera Term de olur.
- Bir COM portu aynı anda tek programda açık olabilir.

### 3. Console key'leri (COM19)

| Key | İşlev |
|---|---|
| `t` | Beacon on/off (MOXA'dan geleni tek başına görmek için) |
| `e` | Echo on/off |
| `s` | Counter'lar |

LED0 heartbeat'tir; LED1 ya da LED2, RS422_2 ya da RS422_3'ten son 200 ms'de veri geldiğini gösterir.

## Test

| Adım | Yapılan | Beklenen |
|---|---|---|
| 1 | Resume | COM19'da başlangıç satırları (aşağıda) |
| 2 | MOXA terminaline bakın | 500 ms'de bir `RS422_x TX #…` satırı |
| 3 | MOXA'da `hello` yazıp Enter | COM19'da `[RS422_x RX] hello`; MOXA'da yazılan geri gelir (echo) |
| 4 | COM19'da `s` | İlgili channel'da `RX … lines` artıyor, `errors P0 F0 O0`, `dropped 0` |
| 5 | COM19'da `t`, sonra MOXA'dan yazın | Beacon durur; MOXA'da yalnızca echo görünür |
| 6 | Kabloyu diğer channel'a takıp 2–4'ü tekrarlayın | Aynı sonuç, diğer channel adıyla |

**Kart console'u (COM19):**

```
RS422_2: 115200 baud (actual 115200), interrupt-driven
RS422_3: 115200 baud (actual 115200), interrupt-driven

Example 01: RS-422 <-> MOXA. Beacon every 500 ms, echo on. Keys: t = beacon on/off, e = echo on/off, s = counters
[RS422_2 RX] hello
RS422_2: TX 120 lines / 3600 bytes (skipped 0) | RX 1 lines / 6 bytes, errors P0 F0 O0 | echo 6 bytes (dropped 0)
```

**MOXA terminali:**

```
RS422_2 TX #00041 t=20512 ms
RS422_2 TX #00042 t=21012 ms
hello                          <- echo
```

`actual` baud ve sayılar ayara ve süreye göre değişebilir. Önemli olan `errors P0 F0 O0` ve `dropped 0`.

### Hata durumunda

| Belirti | Olası neden |
|---|---|
| MOXA'da hiçbir şey yok | MOXA interface RS-232'de; RxD± ↔ Y/Z bağlı değil; baud farklı |
| MOXA'da anlamsız karakterler | Baud farkı ya da RxD+/RxD− ters |
| COM19'da sürekli `<00>` ve `! receiver error: framing` | MOXA TxD± ↔ A/B ters (polarity tuzağı) |
| COM19'da `<FF>`, `<BF>` gibi byte'lar | Receiver hattının bir bacağı açık |
| Debug başlamıyor: "unable to open … FlashPro" | FlashPro5 başka bir programda (VS Code, script, Libero) |

## Dosyalar

| Dosya | Görev |
|---|---|
| `src/main.c` | Kurulum, console key'leri, ana döngü |
| `src/rs422_beacon.*` | Periyodik satır gönderimi (non-blocking) |
| `src/rs422_monitor.*` | Byte → satır, receiver error sayımı, callback |
| `src/rs422_echo.*` | Echo; TX buffer doluysa `dropped` sayar |
| `Makefile`, `.project`, `.cproject`, `01_example-rs422-moxa Debug.launch` | SoftConsole Makefile projesi ve debug ayarı (eSRAM load, SP/VTOR, `main`'de durma) |

Debug için breakpoint olarak `on_rx_line()` uygun. Expressions'a `g_tx`, `g_rx`, `g_echo` eklenebilir; gelen satırın byte'larını görmek için `*line@len` kullanılabilir.

## Son sonuç

- **01.12.2026:** MOXA ile iki channel'da beacon, receive ve echo doğrulandı.
- Önce kanallar birbirine çapraz bağlanarak (RS422_2 ↔ RS422_3) test edildi: 35/35 PASS.
