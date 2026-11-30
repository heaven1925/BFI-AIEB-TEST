/*
 * HI-3593 kesmeli alim: alici FIFO'su -> halka tampon.
 *
 * Akis: HI-3593 gecerli bir kelime aldiginda RxINT pinine darbe verir (FLAGINT = 0x00,
 * varsayilan). Platform bu pinin yukselen kenarinda kesme uretir ve kesme icinde
 * hi3593_rxq_service() cagirir; o da entegrenin FIFO'su bosalana kadar kelimeleri okuyup
 * kuyruga koyar. Uygulama kelimeleri hi3593_rxq_pop() ile alir.
 *
 * Kenar kacirilsa bile veri kaybolmaz: sonraki kesmede ya da hi3593_rxq_service()'in
 * yoklama olarak cagrilmasinda FIFO'nun tamami okunur.
 *
 * SPI veri yolu kesme icinden kullanildigi icin veri yolunun kilidi (io_spi_bus_ops_t.lock)
 * tanimli olmalidir. Kesmeli alim acikken uygulama ayni aliciyi hi3593_rx_read() ile
 * okumamalidir.
 */
#ifndef HI3593_RXQ_H
#define HI3593_RXQ_H

#include <stdbool.h>
#include <stdint.h>
#include "hi3593/hi3593.h"
#include "ringbuf/ringbuf.h"

typedef struct {
    const hi3593_t *dev;
    hi3593_rx_t rx;
    ringbuf_t q;                    /* a429 kelimeleri (uint32_t) */
    volatile uint32_t services;     /* service cagri sayisi (kesme sayisi) */
    volatile uint32_t words;        /* kuyruga konan kelime */
    volatile uint32_t spi_errors;
} hi3593_rxq_t;

/* storage: capacity adet uint32_t (2'nin kuvveti). */
bool hi3593_rxq_init(hi3593_rxq_t *q, const hi3593_t *dev, hi3593_rx_t rx,
                     uint32_t *storage, uint32_t capacity);

/* Kesmeden (ya da yoklama olarak) cagrilir: FIFO bosalana kadar oku, kuyruga koy.
 * Okunan kelime sayisini dondurur. */
uint32_t hi3593_rxq_service(hi3593_rxq_t *q);

/* Uygulama tarafi */
bool hi3593_rxq_pop(hi3593_rxq_t *q, uint32_t *word);
uint32_t hi3593_rxq_count(const hi3593_rxq_t *q);
uint32_t hi3593_rxq_dropped(const hi3593_rxq_t *q);   /* kuyruk doluyken kaybedilen */
void hi3593_rxq_clear(hi3593_rxq_t *q);               /* kuyrugu ve sayaclari sifirlar */

#endif /* HI3593_RXQ_H */
