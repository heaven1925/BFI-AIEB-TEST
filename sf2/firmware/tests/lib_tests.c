#include "lib_tests.h"
#include "a429/a429_word.h"
#include "ringbuf/ringbuf.h"

/* ---------------------------------------------------------------- ringbuf */
void lib_test_ringbuf(tk_ctx_t *t, void *arg)
{
    uint32_t mem[8];
    uint8_t bmem[16];
    ringbuf_t rb;
    uint32_t v;
    bool ok = true;

    (void)arg;
    tk_check(t, !ringbuf_init(&rb, mem, sizeof(uint32_t), 6u), "2'nin kuvveti olmayan kapasite reddedilmeli");
    tk_check(t, ringbuf_init(&rb, mem, sizeof(uint32_t), 8u), "init");
    tk_check(t, ringbuf_empty(&rb) && !ringbuf_pop(&rb, &v), "bos tampondan okuma olmamali");

    /* Doldur: 8 kabul, 9. reddedilir ve dropped artar */
    for (uint32_t i = 0; i < 8u; i++) {
        uint32_t w = 0xA4290000u + i;
        ok &= ringbuf_push(&rb, &w);
    }
    v = 0xDEADu;
    tk_check(t, ok && ringbuf_count(&rb) == 8u && ringbuf_free(&rb) == 0u, "8 eleman sigmali");
    tk_check(t, !ringbuf_push(&rb, &v) && rb.dropped == 1u, "dolu tampon yeni elemani reddetmeli");

    /* Sira (FIFO) ve sarma: yarisini oku, 4 daha yaz, hepsini sirayla oku */
    for (uint32_t i = 0; i < 4u; i++) {
        ok &= ringbuf_pop(&rb, &v) && v == 0xA4290000u + i;
    }
    for (uint32_t i = 8; i < 12u; i++) {
        uint32_t w = 0xA4290000u + i;
        ok &= ringbuf_push(&rb, &w);
    }
    for (uint32_t i = 4; i < 12u; i++) {
        ok &= ringbuf_pop(&rb, &v) && v == 0xA4290000u + i;
    }
    tk_check(t, ok && ringbuf_empty(&rb), "FIFO sirasi ve sarma");

    /* Sayaclar 32 bit tasmasinda da dogru calismali */
    rb.head = rb.tail = 0xFFFFFFFEu;
    for (uint32_t i = 0; i < 5u; i++) {
        ok &= ringbuf_push(&rb, &i);
    }
    for (uint32_t i = 0; i < 5u; i++) {
        ok &= ringbuf_pop(&rb, &v) && v == i;
    }
    tk_check(t, ok, "indeks tasmasi (0xFFFFFFFF -> 0)");

    /* Bayt toplu islemleri */
    uint8_t src[20];
    uint8_t dst[20];
    for (uint32_t i = 0; i < sizeof(src); i++) {
        src[i] = (uint8_t)(i * 7u);
    }
    tk_check(t, ringbuf_init(&rb, bmem, 1u, 16u), "bayt tamponu init");
    tk_check(t, ringbuf_write_bytes(&rb, src, 20u) == 16u, "20 bayttan 16'si sigmali");
    tk_check(t, ringbuf_read_bytes(&rb, dst, 10u) == 10u, "10 bayt okunmali");
    tk_check(t, ringbuf_write_bytes(&rb, &src[16], 4u) == 4u, "4 bayt daha (sarma)");
    tk_check(t, ringbuf_read_bytes(&rb, &dst[10], 10u) == 10u, "kalan 10 bayt");
    ok = true;
    for (uint32_t i = 0; i < 16u; i++) {
        ok &= dst[i] == src[i];
    }
    for (uint32_t i = 16; i < 20u; i++) {
        ok &= dst[i] == src[i];
    }
    tk_check(t, ok, "bayt sirasi korunmali");
    if (!tk_failed(t)) {
        tk_info(t, "init, dolma/bosalma, sarma, indeks tasmasi, bayt islemleri dogru");
    }
}

/* ---------------------------------------------------------------- a429_word */
void lib_test_a429_word(tk_ctx_t *t, void *arg)
{
    (void)arg;

    tk_check(t, a429_reverse8(0x01u) == 0x80u && a429_reverse8(0xC8u) == 0x13u &&
                a429_reverse8(0xA5u) == 0xA5u, "reverse8");

    /* Etiket 0310 (sekizlik) = 0xC8, kelimede ters sirada (0x13) durur */
    a429_word_t w = a429_set_label(0u, 0310u);
    tk_check(t, (w & 0xFFu) == 0x13u, "etiket 0310 -> b7..b0 = 0x13 (gelen %02X)", w & 0xFFu);
    tk_check(t, a429_label(w) == 0310u, "etiket geri okunmali");

    /* Alanlar birbirini bozmamali */
    w = a429_make(0203u, 2u, 0x5A5A5u, A429_SSM_BNR_NORMAL);
    tk_check(t, a429_label(w) == 0203u, "make: etiket");
    tk_check(t, a429_sdi(w) == 2u, "make: SDI");
    tk_check(t, a429_data(w) == 0x5A5A5u, "make: veri (gelen %05X)", a429_data(w));
    tk_check(t, a429_ssm(w) == 3u, "make: SSM");
    tk_check(t, a429_parity_ok(w), "make: tek parite");
    tk_check(t, !a429_parity_ok(w ^ 0x00000400u), "tek bit hatasi pariteyi bozmali");
    tk_check(t, a429_set_sdi(w, 1u) == ((w & ~0x300u) | 0x100u), "SDI yalnizca bit 9-10'u degistirmeli");

    /* Parite: tum sifir kelime -> bit 32 = 1 */
    tk_check(t, a429_set_parity(0u) == 0x80000000u, "parite(0) = bit32");
    tk_check(t, a429_set_parity(0x00000001u) == 0x00000001u, "tek sayida 1 -> bit32 = 0");

    /* BNR: 18 anlamli bit + isaret (ARINC 11..29) */
    a429_word_t b = a429_bnr_set(0u, 18u, -1);
    tk_check(t, b == 0x1FFFFC00u, "BNR -1 (18 bit) = 0x1FFFFC00 (gelen %08X)", b);
    tk_check(t, a429_bnr_get(b, 18u) == -1, "BNR -1 geri");
    b = a429_bnr_set(0u, 15u, 12345);
    tk_check(t, a429_bnr_get(b, 15u) == 12345, "BNR +12345 (15 bit)");
    b = a429_bnr_set(0u, 15u, -16384);
    tk_check(t, a429_bnr_get(b, 15u) == -16384, "BNR -16384 (15 bit, en kucuk)");
    tk_check(t, (b & 0x0000FFFFu) == 0u, "BNR 15 bit alttaki bitlere tasmamali");

    /* BCD: 5 basamak, en anlamli 3 bit */
    uint32_t v = 0u;
    a429_word_t d = a429_bcd_set(0u, 5u, 71234u);
    tk_check(t, a429_bcd_get(d, 5u, &v) && v == 71234u, "BCD 71234 (gelen %u)", v);
    tk_check(t, ((d >> 26) & 7u) == 7u, "BCD en anlamli basamak ARINC 27-29'da");
    tk_check(t, !a429_bcd_get(0x0003C000u, 5u, &v), "gecersiz BCD basamagi (>9) reddedilmeli");

    if (!tk_failed(t)) {
        tk_info(t, "etiket/SDI/veri/SSM/parite/BNR/BCD dogru");
    }
}
