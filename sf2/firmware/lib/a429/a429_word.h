/*
 * ARINC 429 kelime yardimcilari (platformdan ve vericiden bagimsiz, saf hesap).
 *
 * Kelime uint32_t olarak "ARINC bit sirasi"nda tutulur: uint32 bit (n-1) = ARINC bit n.
 *
 *   ARINC bit:  32    | 31..30 | 29 ........ 11 | 10..9 | 8 ...... 1
 *   alan     :  P     |  SSM   |  veri (19 bit) |  SDI  |  etiket
 *   uint32   :  b31   | b30..29| b28 ...... b10 | b9..8 | b7 ..... b0
 *
 * Etiket sekizlik yazilir (ornegin 0310) ve hatta en anlamli biti ONCE gider: ARINC bit 1 =
 * etiketin MSB'si. Bu yuzden kelimenin b7..b0 alaninda etiket TERS bit sirasiyla durur;
 * a429_label() / a429_set_label() bu donusumu yapar ve dogal (sekizlik) degerle calisir.
 *
 * Verici/alici entegreleri etiket sirasini kendileri cevirebilir (HI-3593: TCR.TFLIP,
 * RxCR.RFLIP). Entegre ceviriyorsa kelimenin b7..b0'i zaten dogal sirada gelir; o zaman
 * a429_label_raw() kullanin. Hangi ayarin hangi sirayi verdigi gercek bir ARINC cihazi /
 * analizoru ile dogrulanmalidir (entegre ici loopback simetrik oldugu icin bunu gostermez).
 *
 * Parite: ARINC 429 tek parite kullanir (32 bitteki 1 sayisi tek).
 */
#ifndef A429_WORD_H
#define A429_WORD_H

#include <stdbool.h>
#include <stdint.h>

typedef uint32_t a429_word_t;

/* SSM (Sign/Status Matrix) degerleri */
#define A429_SSM_BNR_FAILURE_WARNING  0u
#define A429_SSM_BNR_NO_COMPUTED_DATA 1u
#define A429_SSM_BNR_FUNCTIONAL_TEST  2u
#define A429_SSM_BNR_NORMAL           3u
#define A429_SSM_BCD_PLUS             0u   /* arti, kuzey, dogu, sag, ... */
#define A429_SSM_BCD_NO_COMPUTED_DATA 1u
#define A429_SSM_BCD_FUNCTIONAL_TEST  2u
#define A429_SSM_BCD_MINUS            3u   /* eksi, guney, bati, sol, ... */

/* 8 bitin sirasini ters cevirir (etiket donusumu). */
uint8_t a429_reverse8(uint8_t v);

/* ---- Alanlar */
uint8_t a429_label(a429_word_t w);                 /* dogal (sekizlik) etiket, 0..0377 */
a429_word_t a429_set_label(a429_word_t w, uint8_t label_octal);
uint8_t a429_label_raw(a429_word_t w);             /* b7..b0 oldugu gibi */

uint8_t a429_sdi(a429_word_t w);                   /* 0..3 */
a429_word_t a429_set_sdi(a429_word_t w, uint8_t sdi);

uint32_t a429_data(a429_word_t w);                 /* ARINC bit 11..29, 19 bit */
a429_word_t a429_set_data(a429_word_t w, uint32_t data19);

uint8_t a429_ssm(a429_word_t w);                   /* 0..3 */
a429_word_t a429_set_ssm(a429_word_t w, uint8_t ssm);

/* Etiket, SDI, veri ve SSM'den kelime kurar; parite (bit 32) tek pariteye gore doldurulur. */
a429_word_t a429_make(uint8_t label_octal, uint8_t sdi, uint32_t data19, uint8_t ssm);

/* ---- Parite */
bool a429_parity_ok(a429_word_t w);                /* 32 bitte tek sayida 1 var mi */
a429_word_t a429_set_parity(a429_word_t w);        /* bit 32'yi tek parite icin ayarlar */

/* ---- BNR (ikili, iki'ye tumleyen): isaret ARINC bit 29, anlamli bitler 28'den asagi.
 * sig_bits: isaret haric anlamli bit sayisi (1..18). Donus: LSB biriminde isaretli sayi
 * (gercek deger = sayi x cozunurluk). */
int32_t a429_bnr_get(a429_word_t w, uint8_t sig_bits);
a429_word_t a429_bnr_set(a429_word_t w, uint8_t sig_bits, int32_t count);

/* ---- BCD: en anlamli basamak 3 bit (ARINC 27..29), digerleri 4'er bit asagi dogru.
 * digits: 1..5. Gecersiz basamak (>9) varsa false. */
bool a429_bcd_get(a429_word_t w, uint8_t digits, uint32_t *value);
a429_word_t a429_bcd_set(a429_word_t w, uint8_t digits, uint32_t value);

#endif /* A429_WORD_H */
