# Ballard USB 429 araçları (bilgisayar tarafı)

ARINC 429 dış hat testleri için Python araçları. Cihaz özeti, bacak düzeni ve kelime biçimi: [docs/BALLARD_USB429.md](../../docs/BALLARD_USB429.md).

| Dosya | Görev |
|---|---|
| `a429.py` | `firmware/lib/a429/a429_word.[ch]`'nin Python karşılığı: etiket (sekizlik, hatta ters bit), SDI, veri, SSM, tek parite, BNR. `to_ballard()` / `from_ballard()`: BTIDriver'ın "reversed label" biçimine çeviri |
| `ballard.py` | BTIDriver Python API'si üzerine ince sarmalayıcı. Kanal ayarı, periyodik gönderim (`schedule`), sıralı izleyiciden kayıt toplama (`capture`). Dışarıya yalnızca hat sırası kelimeler verir |
| `ballard_selftest.py` | Ballard'ın kendi doğrulaması: cihaz bilgisi, `CardTest` 0–3, iç self-test yolu loopback'i (her verici → her alıcı, iki hız), parite hatası yakalama. Dış hat kullanmaz |
| `aieb_a429_link_test.py` | AIEB HI-3593 #1 ↔ Ballard dış hat testi; [örnek 02](../../examples/02_example-a429-ballard/README.md) ile çalışır |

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

- Çıkış kodu 0 ise tüm kontroller geçmiştir.
- Çıktılar İngilizcedir ve `[PASS]` / `[FAIL]` satırlarıyla, sonda `== SUMMARY ==` satırıyla biter.
- `aieb_a429_link_test.py` FlashPro5'i (programı yüklemek için) ve konsol portunu kullanır. VS Code debug oturumu ya da açık bir seri terminal varsa önce kapatın.
