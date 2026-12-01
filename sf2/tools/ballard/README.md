# Ballard USB 429 araçları (bilgisayar tarafı)

ARINC 429 dış hat testleri için Python araçları. Cihaz özeti, bacak düzeni ve kelime biçimi: [docs/BALLARD_USB429.md](../../docs/BALLARD_USB429.md).

| Dosya | Görev |
|---|---|
| `a429.py` | `firmware/lib/a429/a429_word.[ch]`'nin Python karşılığı: etiket (sekizlik, hatta ters bit), SDI, veri, SSM, tek parite, BNR. `to_ballard()` / `from_ballard()`: BTIDriver'ın "reversed label" biçimine çeviri |
| `ballard.py` | BTIDriver Python API'si üzerine ince sarmalayıcı. Kanal ayarı, periyodik gönderim (`schedule`, `set_skip`, `transmitted`), anlık gönderim için asenkron liste (`async_list`, `send`), sıralı izleyiciden kayıt toplama (`capture`). Dışarıya yalnızca hat sırası kelimeler verir |
| `ballard_selftest.py` | Ballard'ın kendi doğrulaması: cihaz bilgisi, `CardTest` 0–3, iç self-test yolu loopback'i (her verici → her alıcı, iki hız), parite hatası yakalama. Dış hat kullanmaz |
| `aieb_a429_link_test.py` | AIEB HI-3593 #1 ↔ Ballard dış hat testi; [örnek 02](../../examples/02_example-a429-ic1-ballard/README.md) ile çalışır |
| `aieb_a429ip_link_test.py` | AIEB FPGA ARINC 429 IP çekirdeği (HI-8596 / HI-8591) ↔ Ballard dış hat testi, 2 TX + 2 RX aynı anda; [örnek 05](../../examples/05_example-a429ip-ballard/README.md) ile çalışır |
| `ballard_a429_terminal.py` | Etkileşimli terminal; [örnek 02](../../examples/02_example-a429-ic1-ballard/README.md)'nin Ballard tarafı. CH12 → RX1 (etiket 105 sayaç, 240, 377, 017) ve CH13 → RX2 (106 sayaç, 241, 376, 016) periyodik yayın, gönderilen karelerin TX satırları, CH00'dan alım ve çözme, echo. Tuşlar kartla aynı: `h`/`l`, `b`, `e`, `v`, `q`, `s`, `c`; ek olarak `2` (CH13 yayını), `?` yardım, `x` çıkış |

## Kurulum (bir kez)

```powershell
pip install "<BFI-AIEB-TestWS>\tools\Ballard USB429 Datasheet and Software\USB5G\API\EXAMPLES\PYTHON\btidriver-1.0.1+eb6ee42-py3-none-win_amd64.whl"
pip install pyserial
```

- Ballard sürücüsü kurulu olmalı. Aygıt Yöneticisi'nde "Ballard USB 1553/EBR/429/708/717" görünür.
- Tek cihaz varsa kart numarası 0'dır (`USB5G\TEST\BTITST64.EXE` ile görülebilir).
- Python 3.9 veya üstü gerekir; 3.14 ile denendi.

## Kullanım

```powershell
python tools\ballard\a429.py                    # kütüphane birim kontrolleri
python tools\ballard\ballard_selftest.py         # Ballard öz testi
python tools\ballard\aieb_a429_link_test.py      # örnek 02'yi yükler ve dış hattı sınar
python tools\ballard\aieb_a429_link_test.py --no-load --port COM19
```

```powershell
python tools\ballard\ballard_a429_terminal.py                  # etkileşimli (kart SoftConsole'da çalışırken)
python tools\ballard\ballard_a429_terminal.py --low --no-echo  # 12,5 kbit/s, echo kapalı başla
python tools\ballard\ballard_a429_terminal.py --duration 5     # klavyesiz 5 s çalış, sayaçları yaz
```

**Hangi entegre:** Ballard kanalları her HI-3593 için aynıdır; kablonun yalnızca AIEB ucu taşınır. `--ic N` seçeneği:
- `aieb_a429_link_test.py`'de doğru örneği yükler (1 → örnek 02, 2 → örnek 03, 3 → örnek 04).
- `ballard_a429_terminal.py`'de yalnızca yazıları değiştirir.

```powershell
python tools\ballard\aieb_a429_link_test.py --ic 2
python tools\ballard\ballard_a429_terminal.py --ic 2
```

**IP çekirdeği (örnek 05):** Ballard CH00 ve CH01'i dinler; echo CH00 → CH12, CH01 → CH13.

```powershell
python tools\ballard\aieb_a429ip_link_test.py
python tools\ballard\ballard_a429_terminal.py --ip
```

- Çıkış kodu 0 ise tüm kontroller geçmiştir.
- Çıktılar İngilizcedir ve `[PASS]` / `[FAIL]` satırlarıyla, sonda `== SUMMARY ==` satırıyla biter.
- `aieb_a429_link_test.py` FlashPro5'i (programı yüklemek için) ve konsol portunu kullanır. VS Code debug oturumu ya da açık bir seri terminal varsa önce kapatın.
- `ballard_a429_terminal.py` yalnızca Ballard'ı kullanır. FlashPro5'e ve COM portuna dokunmaz, bu yüzden kart SoftConsole'da debug edilirken çalışabilir.
- Ballard'ı aynı anda tek bir program açabilir: `BTITST64.EXE`, `ballard_selftest.py`, `aieb_a429_link_test.py` ve terminal birlikte çalışmaz.
- **Echo kuralı:** iki uç da kendi yayın etiketlerini taşıyan kelimeleri geri göndermez (`own`). İki tarafın echo'su aynı anda açıkken kelimeler sonsuza kadar gidip gelmez.
