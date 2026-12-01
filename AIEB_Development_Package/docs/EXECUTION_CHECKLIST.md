# Execution Checklist ve çalışma kaydı

Bu dosya geliştirme paketinin oluşturulma sürecini izler. Bir çalışma kesintisinde kaldığı yerden devam etmek için önce bu dosya okunur. Durumlar: `DONE` (çıktı üretildi **ve doğrulandı**), `PARTIAL`, `BLOCKED` (gerekçesi yazılı).

| # | Aşama | Durum | Doğrulama kanıtı |
|---|---|---|---|
| 1 | Repository analizi, baseline snapshot + SHA-256 manifest | DONE | `docs/REPOSITORY_ANALYSIS.md`, `BASELINE.md`, `docs/baseline/BASELINE_MANIFEST.json`; `ci.py` adım `baseline` → 283/283 PASS |
| 2 | Paket mimarisi | DONE | `docs/design/AIEB-SDD.tex`; `inspect_*` kontrolleri PASS |
| 3 | Register map tek kaynak + VHDL/Tcl kontrolü | DONE | `ci.py` adım `regmap` PASS |
| 4 | HAL kütüphanesi, sürücüler, SF2 port | DONE | host, MSVC ve arm build'leri `-Werror` ile temiz |
| 5 | Host test altyapısı (CUnit, mock/fake/stub, JUnit XML) | DONE | `reports/tests/*.xml` |
| 6 | Unit + integration + regression testleri | DONE | 33 + 46 + 8 PASS (GCC ve MSVC+ASan) |
| 7 | Target build, örnekler, HW test uygulaması | DONE | 7 ELF; örnek çıktıları `reports/hardware/examples/` |
| 8 | Requirements (YAML) + SRS/FRS/HSI (LaTeX + PDF) | DONE | 169 requirement; `docs/pdf/AIEB-SRS.pdf`, `AIEB-FRS.pdf`, `AIEB-HSI.pdf` |
| 9 | SDD, STS (LaTeX + PDF) | DONE | `docs/pdf/AIEB-SDD.pdf`, `docs/pdf/AIEB-STS.pdf` |
| 10 | Traceability (CSV/MD/JSON/PDF + kontrol) | DONE | `trace.py` PASS, 0 hata; `TRACEABILITY_MATRIX.pdf` |
| 11 | Coverage, ASan, statik analiz | DONE | line %99.9, branch %97.6, function %100; MSVC /analyze + cppcheck 0 bulgu |
| 12 | FPGA candidate build + simülasyon | DONE | candidate 6B0EFDBE fabric digest = baseline; 4/4 testbench PASS |
| 13 | Donanım doğrulaması | PARTIAL | 15 PASS + stres + Ballard 2/2; TC-0413 NOT RUN (RS-422 kablosu yok) |
| 14 | README, GUIDE, CHANGELOG, RELEASE_NOTES, VERSION | DONE | — |
| 15 | Release paketi, manifest, SHA256SUMS, taşınabilirlik | DONE | `reports/release/portability.json` PASS |
| 16 | FINAL_VERIFICATION_REPORT.md | DONE | — |
| 17 | API dokümanı (Doxygen HTML) | DONE | `docs/api/html`, 0 uyarı |
| 18 | (1.1.0) Sade arayüz `BFI_AIEB_HAL_*` + requirement'lar + host testleri | DONE | SW-REQ-0160..0181; TC-0170..0183, TC-0084 PASS; `bfi_aieb_hal.c` line %100 |
| 19 | (1.1.0) Örneklerin sade arayüze geçişi + kartta otomatik kontrol | DONE | TC-0430..0434 PASS (`reports/hardware/examples.json`), TC-0611 PASS |
| 20 | (1.1.0) Dokümanlar, tam CI, release | DONE | `ci.py --with-sim --with-hw` 20/20 PASS; release v1.1.0 |
| 21 | (1.1.0) BFI-AIEB-EXAMPLE sade arayüze geçiş | DONE | build 0 warning; kartta çalıştı (`BFI-AIEB-EXAMPLE/reports/run_gdb.log`) |

## Çalışma kaydı

- **2026-12-01, baseline:** BFI-AIEB-SF2-TEST (git dışı çalışma kopyası; public repo commit `1f39796` eski bir kopyayı içerir). Bitstream `6B0EDA7A`, checksum `BAB2`.
- **2026-12-01, donanım bulgusu:** stres testi, düşük hızda ilk kelimenin kaybolduğunu gösterdi. Kök neden: `io_delay_ms` erken dönüyordu (D-04). Düzeltildi; stres testi 100/100 PASS.
- **2026-12-01, MSVC bulgusu:** belirsiz değerlendirme sırası (D-05). Düzeltildi.
- **2026-12-01, FPGA:** paket script'leriyle candidate 6B0EFDBE üretildi; fabric digest baseline ile aynı. Karta programlanmadı.
- **2026-12-01, release:** v1.0.0 arşivi üretildi; taşınabilirlik doğrulaması PASS.
- **2026-12-01, araç onayı:** kullanıcı onayıyla tectonic, Doxygen ve cppcheck çalıştırıldı. PDF 6/6, Doxygen 0 uyarı, cppcheck 0 bulgu (1 düzeltme, 3 gerekçeli suppression).
- **2026-12-01, son tam CI:** `ci.py --with-sim --with-hw`, 19/19 adım PASS.
- **2026-12-02, 1.1.0:** kullanıcı isteği: örnekler çok karmaşık, karmaşıklık `BFI_AIEB_HAL_<...>` modülüne gizlensin. Sade arayüz eklendi, örnekler yeniden yazıldı.
- **2026-12-02, trace bulgusu:** `trace.py` donanım sonuç dosyalarını sabit listeden okuyordu; yeni `examples.json` NOT RUN görünüyordu. Liste artık verification.yaml'dan türetiliyor.
- **2026-12-02, son tam CI:** `ci.py --with-sim --with-hw`, 20/20 adım PASS. Ballard echo testi yeni (BFI tabanlı) echo örneğiyle 2/2 PASS. Bitstream salt okunur kontrol edildi: değişmedi.
