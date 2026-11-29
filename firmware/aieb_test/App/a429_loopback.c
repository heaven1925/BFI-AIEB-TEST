#include "a429_loopback.h"
#include "hi3593.h"
#include "main.h"

volatile a429_lb_result_t g_a429_lb[3];
/* AIEB yerel osilatoru 4 MHz olarak olculdu (0x04 ile ic saat ~1000 kHz). DS3593 Tablo 2: 0x04 = 4 MHz. */
volatile uint8_t g_a429_aclk_div = 0x04u;

/* Op-code'lar (DS3593 Rev. E, Tablo 1) */
#define OP_SW_RESET      0x44u /* FIFO'lari ve P-L registerlarini temizler */
#define OP_W_TX_FIFO     0x0Cu
#define OP_TX_SEND       0x40u
#define OP_R_RX1_FIFO    0xA0u
#define OP_R_RX2_FIFO    0xC0u

/* TCR bitleri */
#define TCR_TFLIP    (1u << 6)
#define TCR_TMODE    (1u << 5)
#define TCR_SELFTEST (1u << 4)
#define TCR_ODDEVEN  (1u << 3)
#define TCR_TPARITY  (1u << 2)
#define TCR_RATE     (1u << 0)

/* RCR bitleri */
#define RCR_PARITY   (1u << 3)
#define RCR_RATE     (1u << 0)

#define SR_EMPTY     (1u << 0)

static const uint32_t s_patterns[A429_LB_WORDS] = {
    0x12345678u, 0xA5A5A5A5u, 0x5A5A5A5Au, 0xFFFFFFFFu,
    0x00000001u, 0x80000000u, 0x0F0F0F0Fu, 0xDEADBE00u,
};

/* SELFTEST'te RX2 verinin tumleyenini alir (DS3593 s.12) */
static void complement(const uint32_t *in, uint32_t *out, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        out[i] = ~in[i];
    }
}

/* R1INT / R2INT pinleri, entegre sirasiyla */
typedef struct { GPIO_TypeDef *port; uint16_t pin; } pin_t;
static const pin_t s_r1int[3] = {
    { A429_1_R1INT_GPIO_Port, A429_1_R1INT_Pin },
    { A429_2_R1INT_GPIO_Port, A429_2_R1INT_Pin },
    { A429_3_R1INT_GPIO_Port, A429_3_R1INT_Pin },
};
static const pin_t s_r2int[3] = {
    { A429_1_R2INT_GPIO_Port, A429_1_R2INT_Pin },
    { A429_2_R2INT_GPIO_Port, A429_2_R2INT_Pin },
    { A429_3_R2INT_GPIO_Port, A429_3_R2INT_Pin },
};

/* ---------- mikrosaniye zamanlayici (DWT cevrim sayaci) ---------- */

static void us_timer_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0u;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

static uint32_t us_since(uint32_t start_cyc)
{
    return (DWT->CYCCNT - start_cyc) / (SystemCoreClock / 1000000u);
}

/* ---------- yardimcilar ---------- */

static HAL_StatusTypeDef st_acc;

static uint8_t rd8(hi3593_dev_t dev, uint8_t op)
{
    uint8_t v = 0xEEu;
    st_acc |= HI3593_ReadReg(dev, op, &v);
    return v;
}

static void wr8(hi3593_dev_t dev, uint8_t op, uint8_t v)
{
    st_acc |= HI3593_WriteReg(dev, op, v);
}

static void tx_word(hi3593_dev_t dev, uint32_t w)
{
    uint8_t b[4] = { (uint8_t)(w >> 24), (uint8_t)(w >> 16), (uint8_t)(w >> 8), (uint8_t)w };
    st_acc |= HI3593_Write(dev, OP_W_TX_FIFO, b, 4);
}

static uint32_t rx_word(hi3593_dev_t dev, uint8_t op)
{
    uint8_t b[4] = { 0 };
    st_acc |= HI3593_Read(dev, op, b, 4);
    return ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) | ((uint32_t)b[2] << 8) | b[3];
}

static void latch_int(hi3593_dev_t dev, volatile a429_lb_result_t *r)
{
    if (HAL_GPIO_ReadPin(s_r1int[dev].port, s_r1int[dev].pin) == GPIO_PIN_SET) { r->r1int_seen = 1u; }
    if (HAL_GPIO_ReadPin(s_r2int[dev].port, s_r2int[dev].pin) == GPIO_PIN_SET) { r->r2int_seen = 1u; }
}

/* 0x40 gonderir; TX FIFO bosalana kadar ve ilk kelime RX1'e gelene kadar sureleri olcer,
 * ardindan son kelimenin de alicilara ulasmasi icin bekler. */
static void send_and_wait(hi3593_dev_t dev, volatile a429_lb_result_t *r,
                          uint32_t *first_us, uint32_t *empty_us, uint32_t timeout_us)
{
    uint32_t t0;
    uint8_t got_first = 0u, got_empty = 0u;

    *first_us = 0u;
    *empty_us = 0u;

    st_acc |= HI3593_Command(dev, OP_TX_SEND);
    t0 = DWT->CYCCNT;

    while (us_since(t0) < timeout_us && !(got_first && got_empty)) {
        latch_int(dev, r);
        if (!got_first && (rd8(dev, 0x90) & SR_EMPTY) == 0u) {
            got_first = 1u;
            *first_us = us_since(t0);
        }
        latch_int(dev, r);
        if (!got_empty && (rd8(dev, 0x80) & SR_EMPTY) != 0u) {
            got_empty = 1u;
            *empty_us = us_since(t0);
        }
    }

    /* Son kelime TX FIFO'dan cikinca hala seri hatta olabilir: bir kelime suresi + pay kadar bekle */
    uint32_t extra = (*first_us != 0u) ? (*first_us * 2u + 200u) : timeout_us;
    t0 = DWT->CYCCNT;
    while (us_since(t0) < extra) {
        latch_int(dev, r);
    }
}

/* RX FIFO'yu bosaltir; expected[] ile karsilastirir. Gelen kelime sayisini dondurur. */
static uint8_t drain_rx(hi3593_dev_t dev, uint8_t sr_op, uint8_t fifo_op,
                        const uint32_t *expected, uint8_t n_expected,
                        uint8_t *match, volatile a429_lb_result_t *r)
{
    uint8_t count = 0u;
    *match = 0u;

    for (uint8_t guard = 0u; guard < 32u; guard++) {
        if (rd8(dev, sr_op) & SR_EMPTY) {
            break;
        }
        uint32_t w = rx_word(dev, fifo_op);
        if (count < n_expected && w == expected[count]) {
            (*match)++;
        } else if (r != NULL && r->first_bad_tx == 0u && r->first_bad_rx == 0u) {
            r->first_bad_tx = (count < n_expected) ? expected[count] : 0xFFFFFFFFu;
            r->first_bad_rx = w;
        }
        count++;
    }
    return count;
}

/* ---------- tek entegre ---------- */

static void test_one(hi3593_dev_t dev, volatile a429_lb_result_t *r)
{
    uint8_t m1, m2, cnt;
    uint32_t fus, eus;

    for (uint32_t i = 0; i < sizeof(*r); i++) {
        ((volatile uint8_t *)r)[i] = 0u;
    }
    r->tested = 1u;
    st_acc = HAL_OK;

    /* --- Hazirlik --- */
    wr8(dev, 0x38, g_a429_aclk_div);
    st_acc |= HI3593_Command(dev, OP_SW_RESET);
    wr8(dev, 0x10, 0x00u);                 /* RX1: tum etiketler, parite yok, yuksek hiz */
    wr8(dev, 0x24, 0x00u);                 /* RX2: ayni */
    wr8(dev, 0x34, 0x00u);                 /* RxINT: gecerli kelimede darbe */
    wr8(dev, 0x08, TCR_SELFTEST);          /* SELFTEST, TMODE = 0 (0x40 bekler), yuksek hiz */
    r->tcr_readback = rd8(dev, 0x84);

    /* --- Yuksek hiz: 8 kelime --- */
    for (uint32_t i = 0; i < A429_LB_WORDS; i++) {
        tx_word(dev, s_patterns[i]);
    }
    r->tsr_after_load = rd8(dev, 0x80);

    /* TMODE = 0 iken 0x40 gelmeden hicbir sey gonderilmemeli */
    HAL_Delay(3);
    r->rx_empty_before_send = (uint8_t)(((rd8(dev, 0x90) & SR_EMPTY) != 0u) &&
                                        ((rd8(dev, 0xB0) & SR_EMPTY) != 0u));

    send_and_wait(dev, r, &fus, &eus, 50000u);
    r->first_word_us = fus;
    r->tx_empty_us = eus;
    r->est_internal_khz = (eus != 0u) ? ((A429_LB_WORDS - 1u) * 360u * 1000u) / eus : 0u;
    r->tsr_after = rd8(dev, 0x80);

    {
        uint32_t inv[A429_LB_WORDS];
        complement(s_patterns, inv, A429_LB_WORDS);
        cnt = drain_rx(dev, 0x90, OP_R_RX1_FIFO, s_patterns, A429_LB_WORDS, &m1, r);
        r->rx1_count = cnt; r->rx1_match = m1;
        cnt = drain_rx(dev, 0xB0, OP_R_RX2_FIFO, inv, A429_LB_WORDS, &m2, r);
        r->rx2_count = cnt; r->rx2_match = m2;
    }
    r->rx1sr_after = rd8(dev, 0x90);
    r->rx2sr_after = rd8(dev, 0xB0);

    /* --- Parite --- */
    {
        /* Verici bit32'yi parite ile degistirir; alici PARITY=1 iken tek parite tutarsa bit32'ye 0,
         * tutmazsa 1 yazar (DS3593 s.10). 32 bitin tumleyeni ayni parite sinifinda kalir
         * (32 cift sayi), bu yuzden RX2'de de ayni karar beklenir; bitler 1..31 ters gelir. */
        const uint32_t w = 0x7234ABCDu;
        uint32_t rx1_ok[1]  = { w & 0x7FFFFFFFu };
        uint32_t rx2_ok[1]  = { (~w) & 0x7FFFFFFFu };
        uint32_t rx1_bad[1] = { w | 0x80000000u };
        uint32_t rx2_bad[1] = { (~w) | 0x80000000u };

        wr8(dev, 0x10, RCR_PARITY);
        wr8(dev, 0x24, RCR_PARITY);

        wr8(dev, 0x08, TCR_SELFTEST | TCR_TPARITY);              /* tek parite ekle */
        tx_word(dev, w);
        send_and_wait(dev, r, &fus, &eus, 20000u);
        (void)drain_rx(dev, 0x90, OP_R_RX1_FIFO, rx1_ok, 1, &m1, NULL);
        (void)drain_rx(dev, 0xB0, OP_R_RX2_FIFO, rx2_ok, 1, &m2, NULL);
        r->parity_odd_ok = (uint8_t)(m1 == 1u && m2 == 1u);

        wr8(dev, 0x08, TCR_SELFTEST | TCR_TPARITY | TCR_ODDEVEN); /* cift parite ekle */
        tx_word(dev, w);
        send_and_wait(dev, r, &fus, &eus, 20000u);
        (void)drain_rx(dev, 0x90, OP_R_RX1_FIFO, rx1_bad, 1, &m1, NULL);
        (void)drain_rx(dev, 0xB0, OP_R_RX2_FIFO, rx2_bad, 1, &m2, NULL);
        r->parity_even_flagged = (uint8_t)(m1 == 1u && m2 == 1u);
    }

    /* --- Dusuk hiz: 2 kelime --- */
    {
        static const uint32_t ls[2] = { 0x3C3C3C3Cu, 0x12C3C3C3u };
        uint32_t ls_inv[2];
        complement(ls, ls_inv, 2);
        wr8(dev, 0x10, RCR_RATE);
        wr8(dev, 0x24, RCR_RATE);
        wr8(dev, 0x08, TCR_SELFTEST | TCR_RATE);
        tx_word(dev, ls[0]);
        tx_word(dev, ls[1]);
        send_and_wait(dev, r, &fus, &eus, 100000u);
        r->lowspeed_first_word_us = fus;
        (void)drain_rx(dev, 0x90, OP_R_RX1_FIFO, ls, 2, &m1, NULL);
        (void)drain_rx(dev, 0xB0, OP_R_RX2_FIFO, ls_inv, 2, &m2, NULL);
        r->lowspeed_rx1_match = m1;
        r->lowspeed_rx2_match = m2;
    }

    /* --- Temizlik: SELFTEST kapali, kontrol registerlari varsayilan, FIFO'lar bos --- */
    wr8(dev, 0x08, 0x00u);
    wr8(dev, 0x10, 0x00u);
    wr8(dev, 0x24, 0x00u);
    st_acc |= HI3593_Command(dev, OP_SW_RESET);

    r->spi_error = (uint8_t)(st_acc != HAL_OK);
    r->pass = (uint8_t)(!r->spi_error &&
                        r->tcr_readback == TCR_SELFTEST &&
                        r->tsr_after_load == 0x00u &&
                        r->rx_empty_before_send &&
                        r->rx1_count == A429_LB_WORDS && r->rx1_match == A429_LB_WORDS &&
                        r->rx2_count == A429_LB_WORDS && r->rx2_match == A429_LB_WORDS &&
                        r->tsr_after == 0x01u &&
                        r->rx1sr_after == 0x01u && r->rx2sr_after == 0x01u &&
                        r->parity_odd_ok && r->parity_even_flagged &&
                        r->lowspeed_rx1_match == 2u && r->lowspeed_rx2_match == 2u);
}

void A429_Loopback_RunAll(void)
{
    us_timer_init();
    HI3593_HardwareReset();
    for (int i = 0; i < HI3593_DEV_COUNT; i++) {
        test_one((hi3593_dev_t)i, &g_a429_lb[i]);
    }
}
