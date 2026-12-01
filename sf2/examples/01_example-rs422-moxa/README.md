# Örnek 01: RS-422 ↔ MOXA

AIEB'nin iki RS-422 kanalından (kanal 2 ve 3, FPGA'daki CoreUARTapb) sürekli yayın yapar; gelen her şeyi konsola yazar. FPGA tasarımı değişmez (`aieb_top`).

| Yön | Ne olur |
|---|---|
| TX | Her kanal 500 ms'de bir satır gönderir: `RS422_2 TX #00042 t=12345 ms`. İki kanal yarım periyot kaydırmalıdır |
| RX | Gelen baytlar satırlara bölünür ve konsola yazılır: `[RS422_2 RX] hello`. Satır sonu CR/LF ya da 50 ms sessizliktir. Yazdırılamayan baytlar `<0D>` gibi, alıcı hataları `!` ile yazılır |
| Echo | Alınan her bayt aynı kanaldan hemen geri gönderilir (varsayılan açık). MOXA terminalinde yazdığınız geri gelir; yayın satırlarıyla araya girebilir (`t` ile yayını kapatın). TX tamponu dolarsa (karşı taraf tam hızla sürekli gönderirken) fazlası atılır ve `g_echo[].dropped` artar |

- **Konsol:** MMUART_1 = FlashPro5 COM portu (bu bilgisayarda COM19), 115200 8N1.
- **Konsol tuşları:** `t` yayını açar/kapatır (MOXA'dan geleni yalnız görmek için), `e` echo'yu açar/kapatır, `s` sayaçları yazar.
- **LED'ler:** LED0 kalp atışı; LED1 / LED2 = RS422_2 / RS422_3'ten son 200 ms'de veri geldi.
- **RS-422 ayarı:** 115200 8N1, akış kontrolü yok, kesmeli. Baud: `src/main.c` → `EXAMPLE_BAUD`.

## Dosyalar

| Dosya | Görev |
|---|---|
| `src/main.c` | Kurulum ve ana döngü (sade) |
| `src/rs422_beacon.*` | Yayın: bir porttan periyodik satır, bloklamaz |
| `src/rs422_monitor.*` | Alım: baytları satırlara böler, hataları sayar, geri çağrıyla bildirir; isteğe bağlı ham bayt geri çağrısı |
| `src/rs422_echo.*` | Echo: alınan baytları aynı porttan geri gönderir, atılanları sayar |
| `Makefile` | `../../firmware/Makefile`'ı çağırır; kütüphaneler oradan derlenir. Çıktı: `Debug/rs422_moxa.elf` |
| `.project`, `.cproject` | SoftConsole (Eclipse) Makefile projesi. `firmware` klasörü projeye bağlantı olarak eklidir (kopya değil) |
| `01_example-rs422-moxa Debug.launch` | SoftConsole debug ayarı: OpenOCD + FlashPro5, eSRAM'e yükler, `main`'de durur |

Kütüphaneler (`lib/`, `port/`, `board/`) kopyalanmadı; test yazılımıyla aynı kaynaktır.

## MOXA bağlantısı

MOXA sürücüsünde portun arayüzünü **RS-422** yapın: Aygıt Yöneticisi → Bağlantı noktaları → MOXA portu → Özellikler → Port Setting / Interface = RS-422. Varsayılan genelde RS-232'dir.

| MOXA (RS-422) | AIEB kanalı (SN65HVD33) |
|---|---|
| TxD+ | A (RX+) |
| TxD− | B (RX−) |
| RxD+ | Y (TX+) |
| RxD− | Z (TX−) |
| GND | GND |

**Kutup tuzağı:** TI (SN65) A'yı **+**, B'yi **−** olarak adlandırır. MOXA ve birçok üretici ise A'yı **−**, B'yi **+** olarak adlandırır. Harflere göre değil, **+/−'ye göre** bağlayın. Ters bağlantının belirtisi: alıcı boştayken sürekli `<00>` ve `! receiver error: framing` yazar.

UPort 1100 serisinde DB9 RS-422 bacakları 1 = TxD−(A), 2 = TxD+(B), 3 = RxD+(B), 4 = RxD−(A), 5 = GND olarak bilinir. Kendi modelinizin kılavuzundan doğrulayın.

Tek portlu bir MOXA bir seferde bir kanala bağlanır; diğer kanal yayına devam eder, alıcısı boşta kalır.

## SoftConsole'da açma ve debug

1. **FlashPro5'i boşaltın.** VS Code'da açık debug oturumu ya da `scripts\*.ps1` (test, run, serial) çalışmıyor olmalı. Seri terminal COM19'u açabilir, ama aynı anda yalnızca bir program.
2. **SoftConsole'u açın.** Çalışma alanı (workspace) depo dışında bir klasör olsun, örneğin `C:\Users\<siz>\sc-workspace`.
3. **Projeyi içe aktarın:** File → Import → General → *Existing Projects into Workspace* → Next.
   - *Select root directory:* `...\BFI-AIEB-SF2-TEST\examples\01_example-rs422-moxa`
   - **"Copy projects into workspace" işaretli OLMASIN.** Kopyalanırsa `../../firmware` yolları kırılır.
   - Finish. Project Explorer'da `01_example-rs422-moxa` görünür; içinde `src/` ve bağlantı olarak `firmware/`.
4. **Derleyin:** projeyi seçip Project → Build Project (çekiç simgesi).
   - Console'da `CC ../examples/01_example-rs422-moxa/src/main.c` … `LD …/Debug/rs422_moxa.elf` ve boyut tablosu görünmeli.
   - `make: not found` hatası gelirse: Window → Preferences → MCU → *Global Build Tools Path* = `C:\Microchip\SoftConsole-v2021.1\build_tools\bin`, *Global Arm Toolchains Paths* = `C:\Microchip\SoftConsole-v2021.1\arm-none-eabi-gcc\bin`.
5. **Seri terminali açın:** COM19, 115200 8N1 (PuTTY, Tera Term vb.). MOXA portu için ikinci bir terminal açın; aynı ayarlarla ve kendi COM numarasıyla.
6. **Debug'ı başlatın:** Run → Debug Configurations… → *GDB OpenOCD Debugging* → `01_example-rs422-moxa Debug` → Debug.
   - Bu ayar şunları yapar: OpenOCD (`board/microsemi-cortex-m3.cfg`, M2S090) → `monitor reset init` → ELF'i eSRAM'e yükler → SP ve VTOR'u ayarlar → `main`'de durur.
   - Debug perspektifine geçilsin mi diye sorarsa Yes.
7. **Çalıştırın:** Resume (F8).
   - COM19'da başlangıç satırları görünür: `RS422_2: 115200 baud …`.
   - MOXA terminalinde 500 ms'de bir `RS422_x TX #…` satırları akar.
8. **MOXA'dan gönderin:** MOXA terminalinde bir şey yazıp Enter'a basın. COM19'da `[RS422_x RX] <yazdığınız>` görünür.
9. **Breakpoint ve izleme:**
   - `src/main.c` → `on_rx_line()` içine breakpoint koyun. MOXA'dan her satırda durur; `line` / `len` ve `m->name` görülebilir.
   - Expressions penceresine `g_tx`, `g_rx` ve `g_echo` ekleyin: `lines_sent`, `bytes_sent`, `bytes`, `lines`, `err_framing`, `dropped` …
   - Breakpoint'te gelen satırın baytlarını görmek için Expressions'a `*line@len` ekleyin (sağ tık → Format → Hexadecimal).
   - Durdurulmuşken RS-422 donanım FIFO'ları dolmaya devam eder (256 bayt) ve yazılım tamponu 1024 bayttır; uzun beklemede veri kaybı (taşma) olabilir.
10. **Bitirmek:** Terminate (Ctrl+F2). Program eSRAM'dedir; kart resetlenince ya da enerji kesilince eNVM'deki uygulama geri gelir. eNVM'ye yazılmaz.

## Sorun giderme

| Belirti | Olası neden |
|---|---|
| MOXA'da hiçbir şey yok | MOXA arayüzü RS-232'de; RxD± ↔ Y/Z bağlı değil; baud farklı |
| MOXA'da anlamsız karakterler | Baud farkı ya da RxD+/RxD− ters |
| COM19'da sürekli `[RS422_x RX] <00>…` + `framing` hatası | MOXA TxD± ↔ A/B ters (kutup tuzağı) |
| COM19'da `<FF>`, `<BF>`, `<F5>` gibi baytlar | Alıcının hattı tam bağlı değil (bir bacak açık); vericinin sinyali karışmayla geliyor. Bağlantıyı kontrol edin |
| Debug başlamıyor: "Error: unable to open ... FlashPro" | Başka bir program FlashPro5'i kullanıyor (VS Code debug, `scripts\*.ps1`, FlashPro Express, Libero) |

Komut satırından derleme (SoftConsole'suz): bu klasörde `make` ya da depo kökünden

```powershell
. scripts\env.ps1; make -C examples\01_example-rs422-moxa
```
