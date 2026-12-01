#include "aieb_a429_word.h"

#define LABEL_MASK   0x000000FFu
#define SDI_SHIFT    8u
#define SDI_MASK     (3uL << SDI_SHIFT)
#define DATA_SHIFT   10u
#define DATA_MASK    (0x7FFFFuL << DATA_SHIFT)
#define SSM_SHIFT    29u
#define SSM_MASK     (3uL << SSM_SHIFT)
#define PARITY_BIT   (1uL << 31)

/* ARINC bit n (1..32) -> uint32 bit n-1 */
#define ABIT(n)      ((n) - 1u)

/* @requirement AIEB-LLR-0010 @requirement AIEB-SW-REQ-0131 */
uint8_t a429_reverse8(uint8_t v)
{
    v = (uint8_t)(((v & 0xF0u) >> 4) | ((v & 0x0Fu) << 4));
    v = (uint8_t)(((v & 0xCCu) >> 2) | ((v & 0x33u) << 2));
    v = (uint8_t)(((v & 0xAAu) >> 1) | ((v & 0x55u) << 1));
    return v;
}

uint8_t a429_label_raw(a429_word_t w)
{
    return (uint8_t)(w & LABEL_MASK);
}

/* @requirement AIEB-SW-REQ-0131 */
uint8_t a429_label(a429_word_t w)
{
    return a429_reverse8((uint8_t)(w & LABEL_MASK));
}

/* @requirement AIEB-SW-REQ-0131 */
a429_word_t a429_set_label(a429_word_t w, uint8_t label_octal)
{
    return (w & ~LABEL_MASK) | a429_reverse8(label_octal);
}

uint8_t a429_sdi(a429_word_t w)
{
    return (uint8_t)((w & SDI_MASK) >> SDI_SHIFT);
}

/* @requirement AIEB-SW-REQ-0134 */
a429_word_t a429_set_sdi(a429_word_t w, uint8_t sdi)
{
    return (w & ~SDI_MASK) | (((uint32_t)sdi << SDI_SHIFT) & SDI_MASK);
}

uint32_t a429_data(a429_word_t w)
{
    return (w & DATA_MASK) >> DATA_SHIFT;
}

/* @requirement AIEB-SW-REQ-0134 */
a429_word_t a429_set_data(a429_word_t w, uint32_t data19)
{
    return (w & ~DATA_MASK) | ((data19 << DATA_SHIFT) & DATA_MASK);
}

uint8_t a429_ssm(a429_word_t w)
{
    return (uint8_t)((w & SSM_MASK) >> SSM_SHIFT);
}

/* @requirement AIEB-SW-REQ-0134 */
a429_word_t a429_set_ssm(a429_word_t w, uint8_t ssm)
{
    return (w & ~SSM_MASK) | (((uint32_t)ssm << SSM_SHIFT) & SSM_MASK);
}

static uint32_t popcount32(uint32_t v)
{
    v = v - ((v >> 1) & 0x55555555u);
    v = (v & 0x33333333u) + ((v >> 2) & 0x33333333u);
    v = (v + (v >> 4)) & 0x0F0F0F0Fu;
    return (v * 0x01010101u) >> 24;
}

/* @requirement AIEB-LLR-0011 */
bool a429_parity_ok(a429_word_t w)
{
    return (popcount32(w) & 1u) != 0u;
}

/* @requirement AIEB-SW-REQ-0130 */
a429_word_t a429_set_parity(a429_word_t w)
{
    w &= ~PARITY_BIT;
    return ((popcount32(w) & 1u) != 0u) ? w : (w | PARITY_BIT);
}

/* @requirement AIEB-SW-REQ-0130 */
a429_word_t a429_make(uint8_t label_octal, uint8_t sdi, uint32_t data19, uint8_t ssm)
{
    a429_word_t w = 0u;

    w = a429_set_label(w, label_octal);
    w = a429_set_sdi(w, sdi);
    w = a429_set_data(w, data19);
    w = a429_set_ssm(w, ssm);
    return a429_set_parity(w);
}

/* BNR field: ARINC bits (29 - sig_bits) .. 29, sig_bits + 1 bits including the sign */
/* @requirement AIEB-SW-REQ-0132 */
int32_t a429_bnr_get(a429_word_t w, uint8_t sig_bits)
{
    if (sig_bits < 1u || sig_bits > 18u) {
        return 0;
    }
    uint32_t width = sig_bits + 1u;
    uint32_t lsb = ABIT(29u - sig_bits);
    uint32_t raw = (w >> lsb) & ((1uL << width) - 1u);
    if ((raw & (1uL << sig_bits)) != 0u) {         /* sign bit: extend */
        raw |= ~((1uL << width) - 1u);
    }
    return (int32_t)raw;
}

/* @requirement AIEB-SW-REQ-0132 */
a429_word_t a429_bnr_set(a429_word_t w, uint8_t sig_bits, int32_t count)
{
    if (sig_bits < 1u || sig_bits > 18u) {
        return w;
    }
    uint32_t width = sig_bits + 1u;
    uint32_t lsb = ABIT(29u - sig_bits);
    uint32_t mask = ((1uL << width) - 1u) << lsb;
    return (w & ~mask) | (((uint32_t)count << lsb) & mask);
}

/* Low bit and width of BCD digit d (0 = most significant) */
static void bcd_digit(uint8_t d, uint32_t *lsb, uint32_t *width)
{
    if (d == 0u) {
        *lsb = ABIT(27u);
        *width = 3u;
    } else {
        *lsb = ABIT(27u) - 4u * d;
        *width = 4u;
    }
}

/* @requirement AIEB-SW-REQ-0133 */
bool a429_bcd_get(a429_word_t w, uint8_t digits, uint32_t *value)
{
    uint32_t v = 0u;

    if (digits < 1u || digits > 5u) {
        return false;
    }
    for (uint8_t d = 0; d < digits; d++) {
        uint32_t lsb;
        uint32_t width;
        bcd_digit(d, &lsb, &width);
        uint32_t digit = (w >> lsb) & ((1uL << width) - 1u);
        if (digit > 9u) {
            return false;
        }
        v = v * 10u + digit;
    }
    *value = v;
    return true;
}

/* @requirement AIEB-SW-REQ-0133 */
a429_word_t a429_bcd_set(a429_word_t w, uint8_t digits, uint32_t value)
{
    if (digits < 1u || digits > 5u) {
        return w;
    }
    for (int d = (int)digits - 1; d >= 0; d--) {
        uint32_t lsb;
        uint32_t width;
        bcd_digit((uint8_t)d, &lsb, &width);
        uint32_t mask = ((1uL << width) - 1u) << lsb;
        w = (w & ~mask) | (((value % 10u) << lsb) & mask);
        value /= 10u;
    }
    return w;
}
