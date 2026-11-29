/*
 * HI-3593 dahili loopback (SELFTEST) testi.
 *
 * Kaynak: Holt HI-3593 veri sayfasi DS3593 Rev. E (10/2015).
 *  - TCR bit4 SELFTEST: verici cikisi entegre icinde iki aliciya geri baglanir; dis ARINC
 *    girisleri yok sayilir, hat surucusu NULL durumunda tutulur (hatta veri cikmaz).
 *  - 0x0C: TX FIFO'ya 4 bayt yaz, 0x40: TX FIFO'yu gonder (TMODE = 0 iken).
 *  - 0xA0 / 0xC0: RX1 / RX2 FIFO'dan 4 bayt oku. 0x90 / 0xB0 bit0 = FIFO bos.
 *  - SPI bayt sirasi: [0] = ARINC bit 32..25, [1] = 24..17, [2] = 16..9, [3] = etiket.
 *  - Veri sayfasi s.12 "SELF TEST": veri RX1'e degismeden, RX2'ye TERS (tumleyen) olarak gelir.
 *    Bu yuzden RX2 icin beklenen deger ~gonderilen kelimedir.
 *  - Zamanlama (s.12): yuksek hizda 1 kelime = 32 bit x 10 + 40 bosluk = 360 ic saat darbesi.
 *
 * Sonuclar g_a429_lb[0..2] icindedir (HI-3593 #1..#3).
 */
#ifndef A429_LOOPBACK_H
#define A429_LOOPBACK_H

#include <stdint.h>

#define A429_LB_WORDS 8u

typedef struct {
    uint8_t  tested;
    uint8_t  pass;                 /* asagidaki tum alt testler gectiyse 1 */
    uint8_t  spi_error;

    /* Hazirlik */
    uint8_t  tcr_readback;         /* yazilan TCR geri okunur (beklenen 0x10 = SELFTEST) */
    uint8_t  tsr_after_load;       /* TX FIFO doldurulunca TSR (beklenen 0x00: bos degil) */
    uint8_t  rx_empty_before_send; /* 0x40 gonderilmeden RX bos kaldi mi (TMODE=0 kapisi) */

    /* Yuksek hiz (100 kbps), 8 kelime */
    uint8_t  rx1_count, rx1_match; /* RX1'e gelen / dogru gelen kelime */
    uint8_t  rx2_count, rx2_match; /* RX2'ye gelen / dogru gelen kelime */
    uint8_t  tsr_after;            /* gonderim sonrasi TSR (beklenen 0x01) */
    uint8_t  rx1sr_after, rx2sr_after; /* okumadan sonra (beklenen 0x01) */
    uint32_t first_word_us;        /* 0x40'tan ilk kelimenin RX1'e ulasmasina kadar (us) */
    uint32_t tx_empty_us;          /* 0x40'tan TX FIFO'nun bosalmasina kadar (us) */
    uint32_t est_internal_khz;     /* olculen ic ARINC saati (kHz); dogru ayarda ~1000 olmali.
                                      TFEMPTY son kelime kaydiriciya alininca kalkar: 7 x 360 darbe */
    uint32_t first_bad_tx;         /* ilk hatali kelime: gonderilen */
    uint32_t first_bad_rx;         /*                    alinan      */

    /* Parite (TPARITY + alici PARITY kontrolu) */
    uint8_t  parity_odd_ok;        /* tek parite gonder, tek parite kontrol -> bit32 = 0 (gecti) */
    uint8_t  parity_even_flagged;  /* cift parite gonder, tek parite kontrol -> bit32 = 1 (hata yakalandi) */

    /* Dusuk hiz (12.5 kbps), 2 kelime */
    uint8_t  lowspeed_rx1_match;
    uint8_t  lowspeed_rx2_match;
    uint32_t lowspeed_first_word_us;

    /* Kesme pinleri (yalnizca STM32'ye bagli olan entegre icin anlamli) */
    uint8_t  r1int_seen;           /* R1INT darbesi goruldu */
    uint8_t  r2int_seen;           /* R2INT darbesi goruldu */
} a429_lb_result_t;

extern volatile a429_lb_result_t g_a429_lb[3];

/* ACLK Division Register degeri (veri sayfasi Tablo 2: 0x00 = 1 MHz, 0x02 = 2 MHz, ..., deger = 2 x MHz).
 * Kart uzerindeki yerel osilatorun frekansina gore ayarlanmali. */
extern volatile uint8_t g_a429_aclk_div;

/* Uc entegre icin dahili loopback testini calistirir. */
void A429_Loopback_RunAll(void);

#endif /* A429_LOOPBACK_H */
