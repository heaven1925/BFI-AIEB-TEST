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
    tk_check(t, !ringbuf_init(&rb, mem, sizeof(uint32_t), 6u), "a capacity that is not a power of 2 must be rejected");
    tk_check(t, ringbuf_init(&rb, mem, sizeof(uint32_t), 8u), "init");
    tk_check(t, ringbuf_empty(&rb) && !ringbuf_pop(&rb, &v), "reading from an empty buffer must fail");

    /* Fill: 8 accepted, the 9th rejected and dropped incremented */
    for (uint32_t i = 0; i < 8u; i++) {
        uint32_t w = 0xA4290000u + i;
        ok &= ringbuf_push(&rb, &w);
    }
    v = 0xDEADu;
    tk_check(t, ok && ringbuf_count(&rb) == 8u && ringbuf_free(&rb) == 0u, "8 elements must fit");
    tk_check(t, !ringbuf_push(&rb, &v) && rb.dropped == 1u, "a full buffer must reject a new element");

    /* Order (FIFO) and wrap-around: read half, write 4 more, read all in order */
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
    tk_check(t, ok && ringbuf_empty(&rb), "FIFO order and wrap-around");

    /* The counters must also work across a 32-bit wrap */
    rb.head = rb.tail = 0xFFFFFFFEu;
    for (uint32_t i = 0; i < 5u; i++) {
        ok &= ringbuf_push(&rb, &i);
    }
    for (uint32_t i = 0; i < 5u; i++) {
        ok &= ringbuf_pop(&rb, &v) && v == i;
    }
    tk_check(t, ok, "index wrap (0xFFFFFFFF -> 0)");

    /* Bulk byte operations */
    uint8_t src[20];
    uint8_t dst[20];
    for (uint32_t i = 0; i < sizeof(src); i++) {
        src[i] = (uint8_t)(i * 7u);
    }
    tk_check(t, ringbuf_init(&rb, bmem, 1u, 16u), "byte buffer init");
    tk_check(t, ringbuf_write_bytes(&rb, src, 20u) == 16u, "16 of 20 bytes must fit");
    tk_check(t, ringbuf_read_bytes(&rb, dst, 10u) == 10u, "10 bytes must be read");
    tk_check(t, ringbuf_write_bytes(&rb, &src[16], 4u) == 4u, "4 more bytes (wrap-around)");
    tk_check(t, ringbuf_read_bytes(&rb, &dst[10], 10u) == 10u, "remaining 10 bytes");
    ok = true;
    for (uint32_t i = 0; i < 16u; i++) {
        ok &= dst[i] == src[i];
    }
    for (uint32_t i = 16; i < 20u; i++) {
        ok &= dst[i] == src[i];
    }
    tk_check(t, ok, "byte order must be preserved");
    if (!tk_failed(t)) {
        tk_info(t, "init, fill/drain, wrap-around, index wrap, byte operations correct");
    }
}

/* ---------------------------------------------------------------- a429_word */
void lib_test_a429_word(tk_ctx_t *t, void *arg)
{
    (void)arg;

    tk_check(t, a429_reverse8(0x01u) == 0x80u && a429_reverse8(0xC8u) == 0x13u &&
                a429_reverse8(0xA5u) == 0xA5u, "reverse8");

    /* Label 0310 (octal) = 0xC8 is stored reversed (0x13) in the word */
    a429_word_t w = a429_set_label(0u, 0310u);
    tk_check(t, (w & 0xFFu) == 0x13u, "label 0310 -> b7..b0 = 0x13 (got %02X)", w & 0xFFu);
    tk_check(t, a429_label(w) == 0310u, "label must read back");

    /* Fields must not disturb each other */
    w = a429_make(0203u, 2u, 0x5A5A5u, A429_SSM_BNR_NORMAL);
    tk_check(t, a429_label(w) == 0203u, "make: label");
    tk_check(t, a429_sdi(w) == 2u, "make: SDI");
    tk_check(t, a429_data(w) == 0x5A5A5u, "make: data (got %05X)", a429_data(w));
    tk_check(t, a429_ssm(w) == 3u, "make: SSM");
    tk_check(t, a429_parity_ok(w), "make: odd parity");
    tk_check(t, !a429_parity_ok(w ^ 0x00000400u), "a single-bit error must break parity");
    tk_check(t, a429_set_sdi(w, 1u) == ((w & ~0x300u) | 0x100u), "SDI must change only bits 9-10");

    /* Parity: all-zero word -> bit 32 = 1 */
    tk_check(t, a429_set_parity(0u) == 0x80000000u, "parity(0) = bit32");
    tk_check(t, a429_set_parity(0x00000001u) == 0x00000001u, "odd number of ones -> bit32 = 0");

    /* BNR: 18 significant bits + sign (ARINC 11..29) */
    a429_word_t b = a429_bnr_set(0u, 18u, -1);
    tk_check(t, b == 0x1FFFFC00u, "BNR -1 (18 bit) = 0x1FFFFC00 (got %08X)", b);
    tk_check(t, a429_bnr_get(b, 18u) == -1, "BNR -1 read-back");
    b = a429_bnr_set(0u, 15u, 12345);
    tk_check(t, a429_bnr_get(b, 15u) == 12345, "BNR +12345 (15 bit)");
    b = a429_bnr_set(0u, 15u, -16384);
    tk_check(t, a429_bnr_get(b, 15u) == -16384, "BNR -16384 (15 bit, minimum)");
    tk_check(t, (b & 0x0000FFFFu) == 0u, "BNR 15 bit must not spill into the lower bits");

    /* BCD: 5 digits, the most significant has 3 bits */
    uint32_t v = 0u;
    a429_word_t d = a429_bcd_set(0u, 5u, 71234u);
    tk_check(t, a429_bcd_get(d, 5u, &v) && v == 71234u, "BCD 71234 (got %u)", v);
    tk_check(t, ((d >> 26) & 7u) == 7u, "BCD most significant digit in ARINC 27-29");
    tk_check(t, !a429_bcd_get(0x0003C000u, 5u, &v), "an invalid BCD digit (> 9) must be rejected");

    if (!tk_failed(t)) {
        tk_info(t, "label/SDI/data/SSM/parity/BNR/BCD correct");
    }
}
