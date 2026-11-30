/*
 * SPI veri yolu pin testi (tasinabilir): MOSI-MISO koprusu.
 *
 * Konnektorde MOSI ile MISO birbirine baglanirsa (AIEB/SF2: J38-2 <-> J38-3) gonderilen her
 * bayt ayni anda geri okunur. Bu, SPI'nin FPGA uzerinden pinlere giden yolunu (fabric, I/O
 * ayarlari, konnektor) dogrular. Hicbir CS etkin yapilmaz.
 *
 * Kopru yoksa MISO pull-up ile 1'de kalir (tum baytlar 0xFF) -> test ATLANDI sayilir.
 */
#ifndef SPI_BUS_TESTS_H
#define SPI_BUS_TESTS_H

#include <stdint.h>
#include "io/io_spi.h"
#include "testkit/testkit.h"

typedef struct {
    const io_spi_bus_t *bus;
    const char *bridge_hint;   /* "J38-2 (MOSI) <-> J38-3 (MISO)" gibi */
} spi_bus_fixture_t;

void spi_bus_test_mosi_miso_bridge(tk_ctx_t *t, void *arg);

#endif /* SPI_BUS_TESTS_H */
