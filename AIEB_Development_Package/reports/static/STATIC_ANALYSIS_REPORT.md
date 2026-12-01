# Statik analiz raporu (AIEB Development Package v1.0.0)

**Tarih:** 2026-12-01 · **Komut:** `python scripts/ci.py --steps static` · **Ham çıktılar:** `reports/static/msvc_analyze.txt`, `reports/static/cppcheck.txt`

## Araçlar ve kapsam
| Araç | Sürüm | Kapsam | Ayarlar |
|---|---|---|---|
| MSVC `/analyze` | 14.50 | `src/hal`, `src/drivers`, `src/util` | `/W4 /std:c11` |
| cppcheck | 2.16.0 | `src/hal`, `src/drivers`, `src/util`, `src/port/sf2` | `--enable=warning,style,performance,portability --check-level=exhaustive --inline-suppr` |
| GCC 8.5 / arm-none-eabi-gcc 9.2.1 | — | tüm üretim kodu | strict warning seti + `-Werror` (bkz. `docs/design/CODING_STANDARD.md`) |
| MSVC `/W4 /WX` | 14.50 | HAL ve sürücüler (host build) | — |

Vendor kodu (`third_party/microchip`) ve CUnit analiz dışıdır (üçüncü taraf; ayrı ve gevşek ayarlarla derlenir). MSVC `/analyze` SF2 port'unu derleyemez (GCC inline assembly), bu yüzden port'u cppcheck kapsar.

## Bulgular ve kararlar
| # | Araç | Konum | Bulgu | Karar |
|---|---|---|---|---|
| 1 | MSVC `/W4` (C4700) | `src/hal/aieb_hal_arinc429.c` | `backend(dev, &d)->get_info(d, info)`: fonksiyon belirteci ile argümanın değerlendirme sırası belirsiz | **Gerçek hata, düzeltildi** (D-05) |
| 2 | MSVC `/W4` (C4310) | `src/hal/aieb_hal_arinc429_spi.c` | `(uint8_t)~HI3593_TCR_SELFTEST` sabit kesme uyarısı | **Düzeltildi** (`0xFFu ^ ...`) |
| 3 | cppcheck `constParameterPointer` | `src/port/sf2/sf2_coreuart.c` | `sf2_coreuart_probe` parametresi `const` olabilir | **Düzeltildi** (imza `const sf2_coreuart_t *`) |
| 4 | cppcheck `knownConditionTrueFalse` | `src/util/console/console.c` | genişlik döngüsünün koşulu "her zaman false" | **False positive:** flag döngüsünden sonra `*fmt` '1'..'9' olabilir; unit test TC-0082 `%5d` ile bu yolu çalıştırır. Gerekçeli inline suppression. |
| 5 | cppcheck `objectIndex` | `src/util/console/console.c` | `&ch` sıfırdan farklı indeksle okunabilir | **False positive:** `s == &ch` yalnızca `len == 1` iken; döngü yalnızca `len == 0` dalında. Gerekçeli inline suppression. |
| 6 | cppcheck `constParameterCallback` | `src/util/console/console_tee.c` | `ctx` const olabilir | **Kabul edilmedi:** imza `io_serial_ops_t` callback'i tarafından belirleniyor. Gerekçeli inline suppression. |

## Son durum
- **MSVC `/analyze`:** 0 bulgu.
- **cppcheck (exhaustive):** 0 bulgu. 3 gerekçeli inline suppression; her biri kaynakta yorumla açıklandı.
- **Derleyici warning'leri:** 0 (GCC, arm-none-eabi-gcc, MSVC).

**Ayrıştırıcı doğrulaması:** CI, cppcheck çıktısını `<dosya>:<satır>:<sütun>: <severity>:` biçiminden ayrıştırır. Bilerek hatalı bir dosyada (dizi taşması) bulgu yakalandığı kontrol edildi. İlk denemede ayrıştırıcı eski biçimi aradığı için bulguları kaçırmıştı; düzeltildi.

**MISRA C:** compliance analizi yapılmadı; paket MISRA uyumlu olduğunu iddia etmez.
