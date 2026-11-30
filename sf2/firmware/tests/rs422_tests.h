/*
 * RS-422 / UART hat testi (tasinabilir: yalnizca io_serial_t).
 *
 * Bir test durumu bir VERICI icindir:
 *   1. Kesif: verici kisa bir isaret gonderir; isaretin hangi alicilarda belirdigine bakilir.
 *      Boylece kablolama kodda sabit degildir:
 *        - oz loopback (her SN65'te Y-A, Z-B koprusu)  -> RS422_2 -> RS422_2
 *        - capraz (iki kanal birbirine bagli)            -> RS422_2 -> RS422_3
 *   2. Dogrulama: bulunan her yolda N cerceve gonderilir, bayt bayt karsilastirilir; parite,
 *      cerceve ve tasma hatalari sayilir.
 *
 * Cerceve (RS422_FRAME_LEN bayt): [0] 0xA5  [1] verici no  [2] sira no  [3..] sahte rastgele
 */
#ifndef RS422_TESTS_H
#define RS422_TESTS_H

#include <stdint.h>
#include "io/io_serial.h"
#include "testkit/testkit.h"

#define RS422_FRAME_LEN  16u

typedef struct {
    const char *name;
    const io_serial_t *port;
} rs422_port_t;

typedef struct {
    const rs422_port_t *ports;   /* sistemdeki tum kanallar (alici adaylari) */
    uint32_t n_ports;
    uint32_t tx;                 /* bu testte gonderen kanalin ports[] indeksi */
    uint32_t baud;               /* zaman asimlari icin (gercek baud) */
    uint32_t frames;             /* yol basina cerceve */
} rs422_fixture_t;

void rs422_test_tx_paths(tk_ctx_t *t, void *arg);

#endif /* RS422_TESTS_H */
