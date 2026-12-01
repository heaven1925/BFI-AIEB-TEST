# Example 05: ARINC 429, FPGA IP core + HI-8596 / HI-8591 ↔ Ballard USB 429

## Özet

ARINC 429 protokolünün **FPGA içindeki IP core**'da çalıştığı yolun firmware örneği. IP core'un kaynakları `libero/external/a429_ipcore` altında. Protokolün tamamı IP core'da: bit timing, word assembly, parity ve FIFO'lar. AIEB'deki **HI-8596** yalnızca line driver, **HI-8591** yalnızca line receiver.

İki transmitter ve iki receiver, Ballard USB 429 (UA1420) ile **aynı anda** çalışır. Her kanal üç iş yapar:

- **Beacon:** periyodik word gönderir.
- **Receive:** interrupt ile gelen word'leri alır, decode edip yazar.
- **Echo:** RXn'e gelen word'ü TXn'den geri gönderir.

Ballard tarafı `tools/ballard/ballard_a429_terminal.py --ip` ile normal bir terminalde çalışır.

| | Değer |
|---|---|
| IP core | `a429_apb` (VHDL), wrapper `libero/hdl/a429_ip_aieb.vhd`; FIC_0 APB slot 5, **0x5000_5000**; interrupt MSS_INT_F2M[4] |
| Kanallar | TX1 → HI-8596 #1, TX2 → HI-8596 #2; RX1 ← HI-8591 #1, RX2 ← HI-8591 #2 |
| Speed | 100 kbit/s (high, varsayılan) / 12,5 kbit/s (low). HI-8596 SLP pin'i TX speed ayarını otomatik izler |
| Console | MSS MMUART_1 → FlashPro5 → **COM19**, 115200 8N1 |
| Memory | eSRAM'e yüklenir; eNVM'e yazılmaz |
| FPGA | IP core'lu `aieb_top` bitstream'i gerekir (signature `6B0EDA7A`) |

## Amaç

- FPGA ARINC 429 IP core'unu, HI-8596 / HI-8591 fiziksel katmanıyla birlikte bağımsız bir test cihazına karşı doğrulamak.
- Dört hattı (2 TX path, 2 RX path) aynı anda, iki speed'de denemek.
- IP core ile Ballard arasında **label** bit order, **SDI / data / SSM** ve **parity**'nin `lib/a429` ile birebir uyduğunu göstermek.
- Breakpoint ve Expressions ile incelenebilen, SoftConsole'da debug edilebilir bir başlangıç noktası sağlamak.

## Wiring (UA1420)

| Ballard (HD44) | Yön | AIEB |
|---|---|---|
| CH12 TX+ / TX− (31 / 32) | → | HI-8591 #1 RINA / RINB (IP RX1) |
| CH13 TX+ / TX− (33 / 34) | → | HI-8591 #2 RINA / RINB (IP RX2) |
| CH00 RX+ / RX− (2 / 17) | ← | HI-8596 #1 TXAOUT / TXBOUT (IP TX1) |
| CH01 RX+ / RX− (3 / 18) | ← | HI-8596 #2 TXAOUT / TXBOUT (IP TX2) |
| GND (1, 14 ya da 29) | — | AIEB GND |

- Yön çaprazdır (TX → RX), polarity çaprazlanmaz (+ → +, − → −).
- **FPGA tarafı** (`libero/pins/aieb_sf2_pins.csv`):

  | Sinyal | FPGA pin (J1) | Pin belgesindeki adı |
  |---|---|---|
  | HI-8596 #1 TX1IN / TX0IN / SLP | E5 (44) / D5 (45) / E4 (42) | `..._CH2` / `GPIO_A429_8596_2_SLP` |
  | HI-8596 #2 TX1IN / TX0IN / SLP | G6 (38) / F5 (37) / G5 (36) | `..._CH1` / `GPIO_A429_8596_1_SLP` |
  | HI-8591 #1 ROUTA / ROUTB | C1 (54) / A2 (51) | `A429_IP_RXA/RXB_CH2` |
  | HI-8591 #2 ROUTA / ROUTB | B3 (50) / B2 (49) | `A429_IP_RXA/RXB_CH1` |

  #1 / #2 kartın üzerindeki entegreleri gösterir (01.12.2026'da Ballard ile doğrulandı). Pin belgesi bu iki kanalı ters adlandırıyor: belgedeki CH1 kartta #2'dir. Pinler ve J1 numaraları belgeyle aynı (`check_pins.py --doc`: 0 hata); değişen yalnızca adlar.

- Reset sonrası bütün transmitter'lar kapalıdır. Çıkışlar NULL'da kalır (TX1IN = TX0IN = 0), SLP = 0 olur.

## Çalıştırma

### 0. FPGA (bir kez)

Kartta IP core'lu bitstream olmalı. Bunu VS Code terminalinde ya da PowerShell'de yapın:

```powershell
scripts\fpga.ps1 program        # build\fpga\latest bitstream'ini yazar
scripts\fpga.ps1 info           # signature 6B0ECEF9 görülmeli
```

Bitstream eksikse örnek açılışta `-- ERROR: ARINC 429 IP core not found` yazar.

### 1. Firmware: SoftConsole

1. FlashPro5'i kullanan başka bir debug session açıksa kapatın.
2. **File → Import… → General → Existing Projects into Workspace**, root directory olarak `examples\05_example-a429ip-ballard` seçin.
3. **"Copy projects into workspace" işaretli olmasın.**
4. **Build Project** ile derleyin. Build sonunda `Debug/a429ip_ballard.elf` oluşur.
5. **Run → Debug Configurations… → GDB OpenOCD Debugging → `05_example-a429ip-ballard Debug` → Debug**, ardından **Resume (F8)**.
6. Console'u açın:
   - **Window → Show View → Other… → Terminal**.
   - **Open a Terminal → Serial Terminal**: COM19, 115200, 8, None, 1.
   - Terminale tıklayıp `c` tuşuna basın.

### 2. Ballard: terminal

```powershell
cd C:\Users\dell\Desktop\BFI-AIEB-TestWS\BFI-AIEB-SF2-TEST
python tools\ballard\ballard_a429_terminal.py --ip
```

### 3. Console key'leri

| Key | Kart (COM19) | Ballard terminal |
|---|---|---|
| `h` / `l` | Speed high / low (tüm kanallar ve SLP) | TX speed high / low (RX auto-speed) |
| `b` | Beacon on/off (TX1 + TX2) | CH12 beacon on/off |
| `2` | – | CH13 beacon on/off |
| `e` | Echo on/off | Echo on/off |
| `v` | TX satırları on/off | TX satırları on/off |
| `q` | Quiet | Quiet |
| `k` | Internal loopback on/off: TXn → RXn FPGA içinde, hatlar NULL | – |
| `s` / `c` | Counter'lar / config | Counter'lar / config |
| `x`, Esc | – | Çıkış |

## Test

### A. Kablosuz iç test (`aieb_test`)

IP core'u kablo olmadan internal loopback ile sınar. Tüm test seti ilk açılışta çalışır; yalnızca IP grubunu yeniden çalıştırmak için console'da `i` tuşuna basın.

```powershell
scripts\test.ps1
```

Beklenen çıktı:

```
== ARINC 429 IP core (FPGA, HI-8596 / HI-8591 path) ==
  * A429 IP presence (ID, CFG, SCRATCH)
      ID=0xA4290100 CFG: 2 TX, 2 RX, TX FIFO 32, RX FIFO 64 words
    => PASS
  * A429 IP internal loopback (TX1->RX1, TX2->RX2, 100k + 12.5k, timing)
      TX1 @ 100k: 8 words in 2880 us (expected 2880 us)
    => PASS
  ...
  * A429 IP interrupt-driven RX (MSS_INT_F2M[4] -> queues)
    => PASS
```

### B. Manuel test (SoftConsole + Ballard terminal)

| Adım | Yapılan | Beklenen |
|---|---|---|
| 1 | Kartta `c` | `-- config: A429 IP speed=high beacon=on echo=on quiet=off tx_lines=on loopback=off --` |
| 2 | Ballard terminali `--ip` ile başlat | Kartta `RX1 … echo`, `RX2 … echo`, `RX1/RX2 … own` satırları |
| 3 | Ballard'da `s` | `errors=0`, `wrong_ch=0`; CH00 ve CH01 counter'larında `gaps=0`; `own-ch12` ve `own-ch13` artıyor |
| 4 | Kartta `s` | `fifo_full=0`, `ovf 0`, `dropped=0`; `rx1`, `rx2`, `echoed` artıyor |
| 5 | İki tarafta `l`, sonra `s` | Aynı sonuçlar 12,5 kbit/s'de; Ballard satırlarında `ls` |
| 6 | Kartta `k` | Ballard'a hiçbir şey gelmez (hatlar NULL); kartta yalnızca kendi beacon'ı `own` olarak görünür. Tekrar `k` ile çıkın |

**Kart console'u (COM19):**

```
Example 05: ARINC 429 FPGA IP core (HI-8596 / HI-8591) <-> Ballard USB 429
TX1 W=E002E581 L=201 SDI=1 D=000B9 SSM=3 P=ok beacon    <- TX1 → HI-8596 #1 → Ballard CH00
TX2 W=...      L=221 SDI=2 D=000B9 SSM=3 P=ok beacon    <- TX2 → HI-8596 #2 → Ballard CH01
RX1 W=E00001A2 L=105 SDI=1 D=00000 SSM=3 P=ok echo      <- Ballard CH12 → HI-8591 #1, TX1'den geri
RX2 W=...      L=106 SDI=2 D=00000 SSM=3 P=ok echo      <- Ballard CH13 → HI-8591 #2, TX2'den geri
RX1 W=E002E581 L=201 SDI=1 D=000B9 SSM=3 P=ok own       <- kendi word'ü Ballard echo'suyla döndü
```

**Ballard terminali:**

```
    0.169 CH00 RX hs W=E002E581 L=201 SDI=1 D=000B9 SSM=3 P=ok echo
    0.172 CH01 RX hs W=...      L=221 SDI=2 D=000B9 SSM=3 P=ok echo
    0.263 CH00 RX hs W=600005A2 L=105 SDI=1 D=00001 SSM=3 P=ok own-ch12    <- CH12 → RX1 → TX1 → CH00 OK
    0.264 CH01 RX hs W=...      L=106 SDI=2 D=00001 SSM=3 P=ok own-ch13    <- CH13 → RX2 → TX2 → CH01 OK
```

### C. Otomatik test

SoftConsole debug session'ı ve COM19 terminali kapalıyken:

```powershell
python tools\ballard\aieb_a429ip_link_test.py
```

Script örneği eSRAM'e yükler, Ballard'ı sürer ve kart console'unu okur. İki speed'de şunları sınar:

- IP TX1/TX2 → CH00/CH01: alanlar, counter ve channel ayrımı;
- CH12 → RX1 ile CH13 → RX2, aynı anda;
- iki echo round trip;
- parity error injection;
- internal loopback'te hatların NULL kalması;
- firmware counter'ları.

Beklenen son satır:

```
== SUMMARY: PASSED (0 failure(s)) ==
```

### Hata durumunda

| Belirti | Olası neden |
|---|---|
| `-- ERROR: ARINC 429 IP core not found` | Kartta IP core'suz bitstream var: `scripts\fpga.ps1 program` |
| Ballard'da `WRONG-CH` ya da testte "TX cables swapped" | HI-8596 #1/#2 çıkışları CH00/CH01'e ters takılmış |
| Testte "RX cables swapped" | CH12/CH13 → HI-8591 #1/#2 ters takılmış |
| `ERR(...)`, `P=BAD` | Polarity ters (+/−), speed farkı (`h`/`l` iki tarafta aynı olmalı) |
| Kartta `frame err` artıyor | Speed farkı ya da hatta gürültü / açık bağlantı |
| Ballard'a hiçbir şey gelmiyor | Loopback açık (`k`), HI-8596 beslemesi ya da kablo |

## Dosyalar

| Dosya | Görev |
|---|---|
| `src/main.c` | IP core config, console key'leri, word yazdırma, echo kararı (`echo_word()`, RXn → TXn) |
| `firmware/lib/a429ip/` | IP core driver (`a429ip.*`: register'lar, TX/RX, loopback, label filter) ve interrupt queue'su (`a429ip_rxq.*`) |
| `firmware/lib/a429link/` | Ortak modüller (örnek 02–04 ile aynı): `a429_tx` (HI-3593 ya da IP backend), `a429_beacon`, `a429_monitor` |
| `firmware/tests/a429ip_tests.*` | `aieb_test` içindeki kablosuz IP testleri |
| `libero/hdl/a429_ip_aieb.vhd` | IP core'un AIEB wrapper'ı (generic'ler, scalar port'lar) |
| `Makefile`, `.project`, `.cproject`, `05_example-a429ip-ballard Debug.launch` | SoftConsole Makefile projesi ve debug ayarı |

Debug için breakpoint olarak `on_word()` ya da `echo_word()` uygun. Expressions'a `g_tx`, `g_beacon`, `g_mon`, `g_echo` eklenebilir.

**Uyarı:** debugger'ın Memory view'ında RX DATA register'ını (`0x50005208`, `0x50005248`) okumak FIFO'dan word çeker.

## Son sonuç

- **IP core simülasyonu (QuestaSim):** IP'nin kendi testbench'leri (`tb_a429_tx`, `tb_a429_rx`, `tb_a429_txrx`, `tb_a429_apb`) ALL TESTS PASSED.
- **Bitstream:** signature `6B0EDA7A`, checksum `BAB2`. Timing karşılandı, pin raporu 42/42, pin belgesi denetimi 34/34. #1 / #2 adları kartın fiziksel bağlantısına göre.
- **`aieb_test`, IP grubu:** 6/6 PASS. Internal loopback'te 8 word 2884 µs sürdü (beklenen 2880 µs).
- **`aieb_a429ip_link_test.py`, 01.12.2026:** 75/75 PASS.
  - Dört hat aynı anda, 100 ve 12,5 kbit/s.
  - Bütün alanlar doğru, counter'larda kayıp yok, kanallar arası karışma yok.
  - İki echo round trip doğru.
  - Parity error yakalandı ve geri gönderilmedi.
  - Internal loopback'te hatlar NULL kaldı.
  - Receiver error, frame error, overflow ya da kuyruk kaybı yok.
