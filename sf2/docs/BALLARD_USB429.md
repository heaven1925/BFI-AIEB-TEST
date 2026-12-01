# Ballard (Astronics) USB 429: AIEB ARINC 429 testleri için özet

Kaynak: `BFI-AIEB-TestWS/tools/Ballard USB429 Datasheet and Software/` (MA164 kullanım kılavuzu, MA132 ARINC 429 programlama kılavuzu Rev 7, USB429 veri sayfası, BTIDriver API). Üretici belgeleri bu depoya konmaz; burada yalnızca bu projede gereken bilgiler var.

## Cihaz

- USB 2.0, USB'den beslenir. HD44 dişi D-Sub konnektör; eşleşen erkek konnektör kutudan çıkar.
- Modeller:

  | Model | ARINC 429 kanalları |
  |---|---|
  | UA1410 | 1 alıcı / 1 verici |
  | UA1420 | 4 / 2 |
  | UA1430 | 8 / 4 |
  | UA1440 | 12 / 4 |
  | UA1431 | 8 / 4 + ARINC 717 |

  Model etiketten ya da `BTITST64.EXE`'den okunur.
- Hız kanal başına 12,5 / 100 kb/s; alıcıda otomatik hız algılama var. Standart dışı hız: `BTI429_ParamBitRateConfig`.
- Parite tek / çift / veri olarak seçilebilir. Hata ekleme: parite (`CHCFG429_PARERR`), kelime arası boşluk.
- İç **self-test veri yolu** (`CHCFG429_SELFTEST`) var; dış kablo olmadan cihazın kendisini sınar.
- LED'ler: yeşil = enerji + veri yolu etkinliği; kırmızı yazılımla kontrol edilir. Takınca ikisi yanar, sürücü yüklenince kırmızı söner.

## HD44 bacakları (UA14x0; kanal numaraları modelden bağımsız)

| Sinyal | Kanal | + | − |
|---|---|---|---|
| Alıcı | CH00 | 2 | 17 |
| Alıcı | CH01 | 3 | 18 |
| Alıcı | CH02 | 4 | 19 |
| Alıcı | CH03 | 5 | 20 |
| Alıcı | CH04 … CH07 | 6 … 9 | 21 … 24 |
| Verici | CH12 | 31 | 32 |
| Verici | CH13 | 33 | 34 |
| Verici | CH14 | 35 | 36 |
| Verici | CH15 | 37 | 38 |
| GND | | 1, 14, 29 | |

- UA1410'da yalnızca CH00 (alıcı) ve CH12 (verici) vardır. Kullanılmayan bacaklar boş bırakılır ("Reserved" bacaklara bağlantı yapılmaz).
- **GND, AIEB toprağına bağlanmalı** (kılavuz zorunlu tutuyor).
- ARINC 429 hattında `+` = A, `−` = B. AIEB tarafında verici TXAOUT / TXBOUT, alıcı RINxA / RINxB. A → A, B → B.
- Bir hatta yalnızca **bir verici** olabilir; bir verici birden çok alıcıyı (en çok 20) besleyebilir. Ballard'ın bir verici kanalı altı HI-3593 alıcısının hepsine aynı anda bağlanabilir. HI-3593 vericilerinin her biri ayrı bir Ballard alıcısına gider.

## Kelime biçimi (en kritik nokta)

BTIDriver 32 bitlik kelimeyi **"reversed label"** biçiminde ister ve verir (MA132 Şekil 4.1):

| Değer bitleri | İçerik |
|---|---|
| bit 7..0 | Etiket, **doğal sekizlik okunuşla**: `0206` → `0x86`. Bit 7 = ARINC bit 1 (hatta ilk giden) |
| bit 8..31 | ARINC bit 9..32, standart konumda (SDI b8–9, veri b10–28, SSM b29–30, parite b31) |

Bizim `lib/a429` kütüphanemiz kelimeyi hattaki sırayla tutar (uint32 bit n−1 = ARINC bit n; etiket baytı ters). İki biçim arasındaki dönüşüm yalnızca etiket baytını ters çevirmektir:

```c
ballard = (w & 0xFFFFFF00u) | a429_reverse8((uint8_t)w);   /* ve tersi aynı işlem */
```

Ballard etiketin hattaki sırasını kesin bildiği için, HI-3593'ün TFLIP/RFLIP ayarının hangi sırayı verdiği bu cihazla doğrulanabilir. Bu, projedeki açık konulardan biri.

## Yazılım

- Sürücü ve 64 bit DLL'ler bu bilgisayarda kurulu (`C:\Windows\System32\BTI42964.DLL`, `BTICARD64.DLL`, `BTIUSB64.SYS`).
- **Test aracı:** `USB5G\TEST\BTITST64.EXE`. Cihazı bulur, kart numarası atar (tek cihaz = 0), model / seri no / kanal yapısını gösterir, kendi testini çalıştırır.
- **Python:** `USB5G\API\EXAMPLES\PYTHON\btidriver-1.0.1+…-win_amd64.whl` (`pip install <whl>`). Python ≥ 3.9; uzantılar `python3.dll`'e (kararlı ABI) bağlı. Fonksiyon adları C ile aynı, önek yok: `bticard.CardOpen`, `bti429.ChConfig`, `bti429.MsgDataWr` … C'de ERRVAL döndüren fonksiyonlar hata olunca `DriverError` istisnası atar.
- **C:** `USB5G\API\INCLUDE\BTI429.H`, `BTICARD.H`; `LIB\BTI42964.LIB`, `BTICARD64.LIB`. 17 örnek (`EXAMP1` alıcı … `EXAMP14` BNR/BCD).

### Tipik akış (Python)

```python
from btidriver import bticard, bti429
hcard = bticard.CardOpen(0)
hcore = bticard.CoreOpen(0, hcard)
bticard.CardReset(hcore)
bti429.ChConfig(bti429.CHCFG429_AUTOSPEED, 0, hcore)          # CH0 alıcı
bti429.ChConfig(bti429.CHCFG429_HIGHSPEED, 12, hcore)         # CH12 verici, 100 kb/s
rx = bti429.FilterDefault(bti429.MSGCRT429_DEFAULT, 0, hcore) # tüm etiketler tek kayda
tx = bti429.MsgCreate(bti429.MSGCRT429_DEFAULT, hcore)
bti429.SchedBuild([tx], [100], [200], 12, hcore)              # 100–200 ms'de bir
bti429.MsgDataWr(bti429.FldPutLabel(0, 0o201), tx, hcore)
bticard.CardStart(hcore)
word = bti429.MsgDataRd(rx, hcore)                            # son alınan kelime
bticard.CardStop(hcore); bticard.CardClose(hcard)             # CardClose zorunlu
```

- Zaman damgalı tam kayıt: `bticard.SeqConfig` + `SeqBlkRd` / `SeqFindNext429` (sıralı izleyici).
- Kuyruk gibi alım ya da gönderim: `ListRcvCreate` / `ListXmtCreate`.

## Bu projedeki cihaz ve sonuçlar (01.12.2026)

- **Cihaz:** UA1420, S/N 3216, kart 0. ARINC 429 alıcıları CH0–CH3, vericileri CH12–CH13.
- **Sürücü:** kurulu. Aygıt Yöneticisi'nde "Ballard USB 1553/EBR/429/708/717" (sınıf BTI_AVDBI), durum OK.
- **Ballard öz testi** (`tools/ballard/ballard_selftest.py`): `CardTest` 0–3 geçti. İç self-test yolunda iki verici → dört alıcı, iki hızda 8/8 etiket, 0 hata. Parite hatası ekleme dört alıcıda da yakalandı.
- **AIEB HI-3593 #1 ↔ Ballard** (`tools/ballard/aieb_a429_link_test.py`, örnek 02): 38/38 geçti; son iki kontrol kendi etiketini taşıyan kelimenin geri gönderilmemesi. Etiket bit sırası doğrulandı: `TFLIP = RFLIP = 0` iken HI-3593 SPI kelimesi `lib/a429` biçimiyle aynı.

Araçlar ve kullanım: [tools/ballard/README.md](../tools/ballard/README.md).
- **Etkileşimli kullanım:** kart tarafı örnek 02 SoftConsole'da, Ballard tarafı `tools/ballard/ballard_a429_terminal.py` normal terminalde. İki uçta yayın ve echo açıkken 5 s: hata yok, sayaç kaybı yok, her kelime en fazla bir kez geri döndü.
- **Anlık gönderim:** `ListAsyncCreate(LISTCRT429_FIFO, …)` ile kurulan asenkron liste, `SchedBuild`'den **önce** kurulmalı. Kuyruğa yazılan kelimeleri zamanlayıcı boşluklarda gönderir.
- **`SchedBuild(min, max)`:** gerçek periyot bu aralıkta herhangi bir değer olabilir. `[100, 200]` ms'de ~150 ms ölçüldü; dar aralık (`[100, 110]`) ~107 ms verdi. Sayaç kelimesi `MsgIsAccessed` ile gerçekten gönderildikten sonra güncellenir, böylece her karede bir artar.
