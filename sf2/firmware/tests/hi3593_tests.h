/*
 * HI-3593 testleri (tasinabilir: yalnizca hi3593 surucusu + io arayuzleri).
 *
 *  varlik      : TSR okunur. Bosta 0x01 olmali. 0xFF = MISO bosta (kart/kablo yok, CS/MISO
 *                kopuk), 0x00 = MISO 0'da kalmis.
 *  yazmaclar   : kontrol yazmaclarina desen yazilip geri okunur (MOSI + MISO + CS + SCK
 *                zamanlamasi). Ayrica CS yalitimi: bu entegreye yazilan deger digerlerinde
 *                gorulmemeli (CS'ler karismis/kisa devre mi?).
 *  ic loopback : TCR.SELFTEST ile verici entegre icinde iki aliciya baglanir (hatta veri
 *                cikmaz). Yuksek hiz 8 kelime, parite, dusuk hiz 2 kelime; RX2 tumleyeni alir
 *                (DS3593 s.12). ACLK boleninin dogrulugu olculen kelime suresinden cikarilir.
 *
 * "varlik" gecmeyen entegrede diger testler ATLANDI sayilir.
 */
#ifndef HI3593_TESTS_H
#define HI3593_TESTS_H

#include <stdbool.h>
#include <stdint.h>
#include "hi3593/hi3593.h"
#include "hi3593/hi3593_rxq.h"
#include "testkit/testkit.h"

typedef struct hi3593_fixture {
    const char *name;                      /* "#1" */
    const hi3593_t *dev;
    const io_pin_t *r1int;                 /* NULL olabilir */
    const io_pin_t *r2int;                 /* NULL olabilir */
    uint8_t aclk_div;                      /* kart osilatorune gore (AIEB: 0x04 = 4 MHz) */
    const struct hi3593_fixture *peers;    /* CS yalitimi icin diger entegreler (NULL olabilir) */
    uint32_t n_peers;
    bool present;                          /* varlik testi doldurur */
} hi3593_fixture_t;

void hi3593_test_presence(tk_ctx_t *t, void *arg);
void hi3593_test_registers(tk_ctx_t *t, void *arg);
void hi3593_test_selftest(tk_ctx_t *t, void *arg);

/* Kesmeli alim: SELFTEST ile 8 kelime gonderilir; RxINT kesmesi FIFO'yu kuyruga bosaltmali.
 * Uygulama kuyruktan okur; entegreye ana donguden hic dokunulmaz (gonderim haric). */
typedef struct {
    hi3593_fixture_t *base;
    hi3593_rxq_t *rxq[2];                          /* RX1, RX2 */
    void (*irq_ctl)(uint32_t idx, bool enable);    /* kart: RxINT kesmelerini ac/kapat */
    uint32_t idx;
} hi3593_irq_fixture_t;

void hi3593_test_irq_rx(tk_ctx_t *t, void *arg);

#endif /* HI3593_TESTS_H */
