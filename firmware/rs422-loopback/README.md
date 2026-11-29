# rs422-loopback (kayıtlı sürüm, 26.11.2026)

`aieb_test` projesinin RS-422 öz-loopback testi geçtiği andaki kopyası.

- Test: her SN65 kendi TX çıkışını kendi RX girişine geri alır (Y–A, Z–B köprüsü).
- Bağlantı: RS422_2 TXD = PA2, RXD = PA3; RS422_3 TXD = PD8, RXD = PD9.
- Sonuç: 115200 baud, 16 baytlık çerçeveler, 20 ms aralık; 410 tur / 13120 bayt, 0 hata.
- `rs422-loopback.elf`: o anki derlenmiş görüntü. Yüklemek için:
  `STM32_Programmer_CLI -c port=SWD mode=UR -w rs422-loopback.elf -v -rst`
- Projeyi yeniden derlemek için bu klasörde: `cmake --preset Debug` ardından `cmake --build --preset Debug`.

Bu klasör yalnızca arşiv amaçlıdır; geliştirme `firmware/aieb_test` içinde sürer.
