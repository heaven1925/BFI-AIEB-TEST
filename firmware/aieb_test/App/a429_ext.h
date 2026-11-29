/*
 * HI-3593 dis loopback testi (gercek ARINC 429 hatti uzerinden).
 *
 * Halka baglanti (her TX, diger iki entegreden birer aliciya; A->A, B->B):
 *   #1 TXAOUT/TXBOUT -> #2 RIN1A/B  ve  #3 RIN2A/B
 *   #2 TXAOUT/TXBOUT -> #3 RIN1A/B  ve  #1 RIN2A/B
 *   #3 TXAOUT/TXBOUT -> #1 RIN1A/B  ve  #2 RIN2A/B
 *
 * Baglantilar KOD TARAFINDAN BULUNUR: her TX sirayla tek basina gonderir; hangi alicida
 * kelime belirirse o alici o TX'e bagli kabul edilir (rx_src). Sonraki adimlar bulunan
 * baglantilar uzerinden yapilir. Boylece kablolar asama asama eklenebilir.
 *
 * Kelime bicimi: etiket bayti = 0xC0 | (kaynak entegre << 4) | sira no
 * Sonuclar g_a429_ext icindedir; g_run_aieb_test = 5 ile calistirilir.
 */
#ifndef A429_EXT_H
#define A429_EXT_H

#include <stdint.h>

#define A429_EXT_N 4u   /* her adimda verici basina kelime */
#define A429_EXT_NONE  0xFFu
#define A429_EXT_MULTI 0xFEu

typedef struct {
    uint8_t  count;     /* alinan kelime */
    uint8_t  match;     /* beklenen kaynaktan, beklenen sirada, birebir dogru */
    uint8_t  inverted;  /* beklenen kelimenin tersi geldi: A/B kutbu ters baglanmis olabilir */
    uint8_t  foreign;   /* beklenmeyen kelime (yanlis kaynak / bozuk veri) */
    uint32_t first_bad; /* ilk beklenmeyen kelime (tani icin) */
} a429_rx_stat_t;

typedef struct {
    uint8_t  done;
    uint8_t  spi_error;
    uint8_t  aclk_div;

    /* Adim 1-2: tek verici. [kaynak TX][entegre][alici 0=RX1, 1=RX2] */
    a429_rx_stat_t hs[3][3][2];
    a429_rx_stat_t ls[3][3][2];

    /* Adim 3: uc verici ayni anda. [entegre][alici] */
    a429_rx_stat_t concurrent[3][2];

    /* Bulunan baglantilar: rx_src[entegre][alici] = 0..2 kaynak TX,
     * A429_EXT_NONE = bagli degil, A429_EXT_MULTI = birden fazla TX'ten veri geldi (hata) */
    uint8_t  rx_src[3][2];
    uint8_t  tx_targets[3];   /* TX basina bagli bulunan alici sayisi */

    /* Adim 4-5, verici basina (yalnizca baglantisi bulunan TX'ler icin anlamli) */
    uint8_t  parity_hs_ok[3]; /* yuksek hiz: tum hedef alicilar tek pariteyi dogruladi (bit32 = 0) */
    uint8_t  parity_ls_ok[3]; /* dusuk hiz: ayni */
    uint8_t  hiz_blocked[3];  /* dusuk hizda HIZ=1 iken hicbir aliciya kelime gitmedi */
    uint8_t  hiz_leak[3];     /* HIZ=1 iken alinan toplam kelime */

    /* Ozet (yalnizca bagli alici / vericiler degerlendirilir) */
    uint8_t  tx_pass[3];      /* bagli degilse 0 */
    uint8_t  rx_pass[3][2];   /* bagli degilse 0 */
    uint8_t  n_links;         /* bulunan TX->RX baglanti sayisi */
    uint16_t spi_glitches;    /* SPI saglik denetimi hatasi: >0 ise SONUCLAR GECERSIZ (kablo/temas) */
    uint8_t  all_pass;        /* en az bir baglanti var, SPI temiz ve bulunanlarin hepsi gecti */
} a429_ext_result_t;

extern volatile a429_ext_result_t g_a429_ext;

/* Beklenen TX->RX baglanti sayisi (0 = denetleme). Bulunan baglanti sayisi bundan azsa
 * (bir baglantidan hic kelime gelmediyse) all_pass = 0 olur. */
extern volatile uint8_t g_a429_ext_expected_links;

void A429_Ext_Run(void);

/* ---- Kesintisiz gonderim (olcum icin) ----
 * g_a429_flood_ic = 1..3 yazilinca o entegre TMODE=1 ile surekli kelime gonderir;
 * 0 yazilinca durur ve entegre normal moda doner. g_a429_flood_lowspeed = 1 ise 12.5 kbps. */
extern volatile uint8_t  g_a429_flood_ic;
extern volatile uint8_t  g_a429_flood_lowspeed;
extern volatile uint32_t g_a429_flood_words;   /* gonderilen kelime sayisi */

void A429_Flood_Poll(void);

#endif /* A429_EXT_H */
