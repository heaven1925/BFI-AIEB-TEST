#include "spi_bus_tests.h"

#define BRIDGE_LEN 64u

void spi_bus_test_mosi_miso_bridge(tk_ctx_t *t, void *arg)
{
    const spi_bus_fixture_t *f = (const spi_bus_fixture_t *)arg;
    uint8_t tx[BRIDGE_LEN];
    uint8_t rx[BRIDGE_LEN];
    uint32_t seed = 0xC0FFEEu;
    uint32_t all_ff = 0u;
    uint32_t bad = 0u;
    uint32_t first = BRIDGE_LEN;

    /* 0xFF olmayan desenler: kopru yokken okunan 0xFF ile karismasin */
    for (uint32_t i = 0; i < BRIDGE_LEN; i++) {
        seed = seed * 1664525u + 1013904223u;
        tx[i] = (uint8_t)(seed >> 24);
        if (tx[i] == 0xFFu) {
            tx[i] = 0x7Eu;
        }
    }
    tx[0] = 0x00u;
    tx[1] = 0x55u;
    tx[2] = 0xAAu;
    tx[3] = 0x01u;
    tx[4] = 0x80u;

    if (!tk_check(t, io_spi_transfer(f->bus, tx, rx, BRIDGE_LEN) == IO_OK, "SPI aktarim hatasi")) {
        return;
    }
    for (uint32_t i = 0; i < BRIDGE_LEN; i++) {
        if (rx[i] == 0xFFu) {
            all_ff++;
        }
        if (rx[i] != tx[i]) {
            if (first == BRIDGE_LEN) {
                first = i;
            }
            bad++;
        }
    }

    if (all_ff == BRIDGE_LEN) {
        tk_skip(t, "MISO hep 1 (0xFF): kopru takili degil. Denemek icin: %s", f->bridge_hint);
        return;
    }
    if (bad == 0u) {
        tk_info(t, "%u bayt gonderildi, ayni anda dogru geri okundu (%s)",
                BRIDGE_LEN, f->bridge_hint);
    } else {
        tk_check(t, false, "%u/%u bayt yanlis; ilk #%u: gonderilen %02X okunan %02X",
                 bad, BRIDGE_LEN, first, tx[first], rx[first]);
    }
}
