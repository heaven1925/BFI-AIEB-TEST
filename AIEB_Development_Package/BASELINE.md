# Baseline (referans alınan doğrulanmış sistem)

Geliştirme paketi, donanımda doğrulanmış **BFI-AIEB-SF2-TEST** projesinden türetildi. Bu doküman o baseline'ı tanımlar. Değişmezlik kanıtı `docs/baseline/BASELINE_MANIFEST.json` dosyasındaki SHA-256 değerleridir.

## Tanım

| Öğe | Değer |
|---|---|
| Baseline kökü | `BFI-AIEB-TestWS/BFI-AIEB-SF2-TEST` (çalışma kopyası; git deposu değil) |
| Snapshot | `BFI-AIEB-TestWS/baseline/AIEB_SF2_baseline_2026-12-01.zip`, SHA-256 `fd7740725fb8027d4c1076c8a3e22ed25f8faaaf141146f83b6e6116959e5505` |
| Manifest | `docs/baseline/BASELINE_MANIFEST.json`: 283 dosya, dosya başına SHA-256 |
| Git | Public repo `github.com/heaven1925/BFI-AIEB-TEST`, commit `1f39796`; `sf2/` altında **daha eski** bir kopya var (IP core çalışması yok). Dosya kimliği bu yüzden commit'e değil manifest'e dayanır. |
| Bitstream | `fpga/bitstream/baseline/6B0EDA7A/bitstream/sf2_aieb.stp`, SHA-256 `d60cc2785a7d4de1179738f43694177e8637d4d79c8e5527836c14223a531bba`, USERCODE `6B0EDA7A`, kartın bildirdiği checksum `BAB2`, build 2026-12-01 17:32 |
| Cihaz | SmartFusion2 M2S090TS, 484 FBGA, speed grade -1, 1.2 V, COM (M2S090TS-EVAL-KIT) |

## Toolchain (baseline'ın derlendiği ortam)

| Araç | Sürüm |
|---|---|
| SoftConsole | v2021.1 |
| arm-none-eabi-gcc | xPack GNU Arm Embedded GCC 9.2.1 20191025 |
| OpenOCD | xPack OpenOCD (Microchip SoftConsole build) 0.10.0+dev-00859 |
| Libero SoC | 2025.2 (QuestaSim Pro ile) |
| Python | 3.14.3 |

## Build konfigürasyonu
- **Firmware:** `firmware/Makefile`, eSRAM linker script'i.
- **Optimizasyon:** `-O0`; `aieb_test` için `-Og`.
- **FPGA:** `libero/scripts/create_project.tcl` ve `build.tcl`, pin map `libero/pins/aieb_sf2_pins.csv`.

## Donanım konfigürasyonu
- **Kart:** M2S090TS-EVAL-KIT + AIEB (pin-to-pin konnektör), P18 = 2-3 (PL SPI), P19 = 2-3.
- **ARINC 429 test cihazı:** Ballard UA1420 S/N 3216.
  - CH12 → HI-8591 #1, CH13 → HI-8591 #2,
  - HI-8596 #1 → CH00, HI-8596 #2 → CH01.
- **Konsol:** MMUART_1 = FlashPro5 kanal D (bu bilgisayarda COM19).

## Mevcut test sonuçları (tarihsel kanıt)

**Kullanıcının donanımda yaptığı ve bildirdiği testler** yeni paketin doğrulaması sayılmaz; yalnızca baseline'ın çalıştığının kanıtıdır.

| Kaynak | Sonuç |
|---|---|
| `build/_log/test-20261201-173851.log` | aieb_test: 35 PASS, 6 FAIL (RS-422 hat testleri, kablo yok), IP core 6/6 |
| `build/_log/test-20261201-113502.log` | RS-422 ch2↔ch3 çapraz kablo ile: 35/35 PASS |
| 01.12.2026 oturumu | `aieb_a429ip_link_test.py` 75/75 PASS (4 hat, iki hız, Ballard); HI-3593 #1 Ballard link test 38/38 PASS |
| Kullanıcı ekran görüntüsü 01.12.2026 | SoftConsole'da example 05 + Ballard terminali: beacon, RX ve echo dört hatta çalışıyor |

**Bu çalışmada paket üzerinden gerçekten çalıştırılan testler** `FINAL_VERIFICATION_REPORT.md` içindedir: host, FPGA simülasyonu, donanım ve Ballard testleri.

## Baseline'ın korunması
- Baseline ağacına bu çalışmada **hiç yazılmadı**. Doğrulama komutu (paket kökünden): `python scripts/baseline_snapshot.py --source ../BFI-AIEB-SF2-TEST --verify docs/baseline/BASELINE_MANIFEST.json` → `283/283 files unchanged -> PASS`.
- Doğrulanmış bitstream `fpga/bitstream/baseline/` altında değişmez artifact olarak duruyor. Yeni build'ler `fpga/bitstream/candidates/` altına gider ve "not hardware verified" olarak işaretlenir.
- Karttaki FPGA tasarımı değiştirilmedi (karta programlama yapılmadı). Testler yalnızca eSRAM'e yüklendi; eNVM'e dokunulmadı.

## Regression altyapısı
`scripts/gen_regression_golden.py`, baseline'ın sürücü kaynaklarını manifest'e karşı doğruluyor ve aynı senaryoları cihaz modelleriyle çalıştırıp golden trace üretiyor (`tests/regression/golden`). Bu kaynaklara tek müdahale, a429ip register erişiminin modele yönlendirilmesi. `aieb_regression_tests`, paket kodunun SPI ve register erişim dizilerini bu golden'larla birebir karşılaştırıyor.
