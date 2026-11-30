/*
 * Halka tampon (ring buffer): tek ureticili / tek tuketicili (SPSC), kilitsiz.
 *
 * Tipik kullanim: kesme (ISR) uretir, ana dongu tuketir (ya da tersi: ana dongu TX'e yazar,
 * TX kesmesi bosaltir). Bir uc yalnizca head'i, diger uc yalnizca tail'i yazar; bu yuzden
 * tek cekirdekte kesme kapatmadan guvenlidir. Iki ureticili (ornegin iki ayri kesme ayni
 * tampona yazarsa) kullanim icin cagiran taraf kilit saglamalidir.
 *
 * Eleman boyutu serbesttir (bayt, ARINC kelimesi, yapi). Kapasite 2'nin kuvveti olmali.
 * Bellek cagirandan gelir (statik dizi); heap kullanilmaz.
 */
#ifndef RINGBUF_H
#define RINGBUF_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t *buf;
    uint32_t elem_size;
    uint32_t mask;              /* kapasite - 1 */
    volatile uint32_t head;     /* uretici yazar (toplam yazilan eleman) */
    volatile uint32_t tail;     /* tuketici yazar (toplam okunan eleman) */
    volatile uint32_t dropped;  /* doluyken itilip atilan eleman sayisi */
} ringbuf_t;

/* storage: capacity * elem_size bayt. capacity 2'nin kuvveti degilse false. */
bool ringbuf_init(ringbuf_t *rb, void *storage, uint32_t elem_size, uint32_t capacity);

/* Uretici tarafi. Doluysa false (dropped artar). */
bool ringbuf_push(ringbuf_t *rb, const void *elem);

/* Tuketici tarafi. Bossa false. */
bool ringbuf_pop(ringbuf_t *rb, void *elem);
bool ringbuf_peek(const ringbuf_t *rb, void *elem);

uint32_t ringbuf_count(const ringbuf_t *rb);
uint32_t ringbuf_free(const ringbuf_t *rb);
uint32_t ringbuf_capacity(const ringbuf_t *rb);
static inline bool ringbuf_empty(const ringbuf_t *rb) { return rb->head == rb->tail; }

/* Bayt tamponlari icin toplu islemler (UART). Aktarilan bayt sayisini dondurur. */
uint32_t ringbuf_write_bytes(ringbuf_t *rb, const uint8_t *src, uint32_t len);
uint32_t ringbuf_read_bytes(ringbuf_t *rb, uint8_t *dst, uint32_t len);

/* Tuketici tarafindan cagrilmali (ya da her iki uc dururken). */
void ringbuf_clear(ringbuf_t *rb);

#endif /* RINGBUF_H */
