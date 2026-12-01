/*
 * ARINC 429 word helpers (platform and transceiver independent, pure computation).
 *
 * A word is held as uint32_t in "ARINC bit order": uint32 bit (n-1) = ARINC bit n.
 *
 *   ARINC bit:  32    | 31..30 | 29 ........ 11 | 10..9 | 8 ...... 1
 *   field    :  P     |  SSM   |  data (19 bit) |  SDI  |  label
 *   uint32   :  b31   | b30..29| b28 ...... b10 | b9..8 | b7 ..... b0
 *
 * Labels are written in octal (for example 0310) and are transmitted most significant bit
 * FIRST: ARINC bit 1 = label MSB. Therefore the label sits in b7..b0 in REVERSED bit order;
 * a429_label() / a429_set_label() perform this conversion and work with the natural (octal)
 * value.
 *
 * Transceivers may reverse the label themselves (HI-3593: TCR.TFLIP, RxCR.RFLIP). If the
 * device reverses it, b7..b0 of the word already hold the natural order; use a429_label_raw()
 * in that case. Verified on hardware with a Ballard USB 429 (2026-12-01): with TFLIP = 0 and
 * RFLIP = 0 the HI-3593 SPI word is exactly this wire-order format in both directions.
 *
 * Interoperability: Ballard BTIDriver uses the "reversed label" format, i.e. b7..b0 hold the
 * natural octal label and all other bits are as above. Convert by reversing the low byte only.
 *
 * Parity: ARINC 429 uses odd parity (the number of ones in all 32 bits is odd).
 */
#ifndef A429_WORD_H
#define A429_WORD_H

#include <stdbool.h>
#include <stdint.h>

typedef uint32_t a429_word_t;

/* SSM (Sign/Status Matrix) values */
#define A429_SSM_BNR_FAILURE_WARNING  0u
#define A429_SSM_BNR_NO_COMPUTED_DATA 1u
#define A429_SSM_BNR_FUNCTIONAL_TEST  2u
#define A429_SSM_BNR_NORMAL           3u
#define A429_SSM_BCD_PLUS             0u   /* plus, north, east, right, ... */
#define A429_SSM_BCD_NO_COMPUTED_DATA 1u
#define A429_SSM_BCD_FUNCTIONAL_TEST  2u
#define A429_SSM_BCD_MINUS            3u   /* minus, south, west, left, ... */

/* Reverses the order of 8 bits (label conversion). */
uint8_t a429_reverse8(uint8_t v);

/* ---- Fields */
uint8_t a429_label(a429_word_t w);                 /* natural (octal) label, 0..0377 */
a429_word_t a429_set_label(a429_word_t w, uint8_t label_octal);
uint8_t a429_label_raw(a429_word_t w);             /* b7..b0 as is */

uint8_t a429_sdi(a429_word_t w);                   /* 0..3 */
a429_word_t a429_set_sdi(a429_word_t w, uint8_t sdi);

uint32_t a429_data(a429_word_t w);                 /* ARINC bits 11..29, 19 bits */
a429_word_t a429_set_data(a429_word_t w, uint32_t data19);

uint8_t a429_ssm(a429_word_t w);                   /* 0..3 */
a429_word_t a429_set_ssm(a429_word_t w, uint8_t ssm);

/* Builds a word from label, SDI, data and SSM; parity (bit 32) is set for odd parity. */
a429_word_t a429_make(uint8_t label_octal, uint8_t sdi, uint32_t data19, uint8_t ssm);

/* ---- Parity */
bool a429_parity_ok(a429_word_t w);                /* odd number of ones in 32 bits? */
a429_word_t a429_set_parity(a429_word_t w);        /* sets bit 32 for odd parity */

/* ---- BNR (binary, two's complement): sign at ARINC bit 29, significant bits from 28 down.
 * sig_bits: number of significant bits excluding the sign (1..18). Returns a signed count in
 * LSB units (engineering value = count x resolution). */
int32_t a429_bnr_get(a429_word_t w, uint8_t sig_bits);
a429_word_t a429_bnr_set(a429_word_t w, uint8_t sig_bits, int32_t count);

/* ---- BCD: the most significant digit has 3 bits (ARINC 27..29), the others 4 bits each,
 * going down. digits: 1..5. Returns false if a digit is invalid (> 9). */
bool a429_bcd_get(a429_word_t w, uint8_t digits, uint32_t *value);
a429_word_t a429_bcd_set(a429_word_t w, uint8_t digits, uint32_t value);

#endif /* A429_WORD_H */
