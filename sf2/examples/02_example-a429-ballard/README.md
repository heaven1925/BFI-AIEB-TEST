# Örnek 02: ARINC 429, HI-3593 #1 ↔ Ballard USB 429

AIEB'deki HI-3593 #1 ile Ballard USB 429 (UA1420) arasında iki yönlü ARINC 429 haberleşmesi. Kelimeler `lib/a429` ile kurulur ve çözülür. FPGA tasarımı değişmez (`aieb_top`).

| İşlev | Ne olur |
|---|---|
| Yayın | HI-3593 #1, 100 ms'de bir dört kelime gönderir: etiket 201 (veri = artan sayaç), 202 (`55555`), 310 (`2AAAA`), 001 (`00001`) |
| Alım | RX1/RX2'ye gelen kelimeler kesmeyle (RxINT → kuyruk) alınır, `lib/a429` ile çözülür ve konsola yazılır: `RX1 W=648D15A2 L=105 SDI=1 D=12345 SSM=3 P=ok` |
| Echo | RX1'e doğru paritede gelen her kelime TX'ten değişmeden geri gönderilir |

- **Konsol:** MMUART_1 = FlashPro5 COM portu (bu bilgisayarda COM19), 115200 8N1.
- **Konsol tuşları:**

  | Tuş | İşlev |
  |---|---|
  | `h` / `l` | Yüksek (100 kbit/s) / düşük (12,5 kbit/s) hız |
  | `t` / `r` | TFLIP / RFLIP aç-kapat (etiket bit sırası denemesi) |
  | `b` | Yayın aç/kapat |
  | `e` | Echo aç/kapat |
  | `q` | Sessiz mod (alınan kelimeleri yazdırma) |
  | `s` | Sayaçlar |
  | `c` | Mevcut ayar |

- **Ayarlar** (`hi3593_configure()`): ACLKDIV 0x04 (4 MHz), TFLIP = RFLIP = 0. Parite yazılımda: TX'te `a429_make()` / `a429_set_parity()`, RX'te `a429_parity_ok()`. HI-3593'ün kendi parite üretimi ve denetimi kapalı, böylece bit 32 hattaki gibi görülür.
- **LED'ler:** LED0 kalp atışı, LED1 = RX1'e kelime geldi.

## Bağlantı (UA1420)

| Ballard (HD44) | Yön | AIEB, HI-3593 #1 |
|---|---|---|
| CH12 TX+ (31) | → | RIN1A (RX1 +) |
| CH12 TX− (32) | → | RIN1B (RX1 −) |
| CH00 RX+ (2) | ← | TXAOUT (TX +) |
| CH00 RX− (17) | ← | TXBOUT (TX −) |
| GND (1, 14 ya da 29) | — | AIEB GND |

Yön çaprazdır (TX → RX), kutup çaprazlanmaz (+ → +, − → −).

## Dosyalar

| Dosya | Görev |
|---|---|
| `src/main.c` | Kurulum, konsol tuşları, alınan kelimeleri yazdırma ve echo |
| `src/a429_tx.*` | Kelimeyi HI-3593 TX FIFO'suna yazar (FIFO doluysa sayar, beklemez) |
| `src/a429_beacon.*` | Kelime tablosunu periyodik gönderir; bir etiketin verisi sayaç |
| `src/a429_monitor.*` | RX1/RX2 kuyruklarını boşaltır, pariteyi yazılımda denetler, geri çağrıyla bildirir |
| `Makefile`, `.project`, `.cproject`, `02_example-a429-ballard Debug.launch` | SoftConsole Makefile projesi ve debug ayarı (örnek 01 ile aynı yapı) |

## Çalıştırma

**Otomatik test (önerilen):** örneği yükler, Ballard'ı sürer, konsolu okur, iki hızı ve iki yönü denetler.

```powershell
python tools\ballard\aieb_a429_link_test.py
```

**SoftConsole'da debug:** örnek 01'deki adımların aynısı. Klasör `examples\02_example-a429-ballard`; içe aktarırken **"Copy projects into workspace" işaretli olmasın**. Debug ayarı `02_example-a429-ballard Debug`.

Breakpoint için uygun yer `on_word()`. Expressions penceresine `g_tx`, `g_beacon`, `g_mon` eklenebilir.

**Komut satırından:**

```powershell
. scripts\env.ps1; make -C examples\02_example-a429-ballard
scripts\run.ps1 -Elf examples\02_example-a429-ballard\Debug\a429_ballard.elf
```

## Son sonuç (01.12.2026)

`aieb_a429_link_test.py`: 36/36 geçti.
- Yayın ve alım 100 ve 12,5 kbit/s'de doğru.
- Sayaç kaybı yok, echo doğru.
- Parite hatası `P=BAD` olarak yakalandı ve geri gönderilmedi.
- Etiket bit sırası TFLIP = RFLIP = 0 ile `lib/a429` biçimine uyuyor.
