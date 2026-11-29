#include "a429_ext.h"
#include "a429_loopback.h"   /* g_a429_aclk_div */
#include "hi3593.h"
#include "main.h"

volatile a429_ext_result_t g_a429_ext;
volatile uint8_t g_a429_ext_expected_links = 0u;

volatile uint8_t  g_a429_flood_ic = 0u;
volatile uint8_t  g_a429_flood_lowspeed = 0u;
volatile uint32_t g_a429_flood_words = 0u;

/* Op-code'lar ve bitler: DS3593 Rev. E */
#define OP_W_TCR      0x08u
#define OP_W_TX_FIFO  0x0Cu
#define OP_W_RX1CR    0x10u
#define OP_W_RX2CR    0x24u
#define OP_W_ACLK     0x38u
#define OP_TX_SEND    0x40u
#define OP_SW_RESET   0x44u

#define TCR_HIZ       (1u << 7)
#define TCR_TPARITY   (1u << 2)
#define TCR_RATE      (1u << 0)
#define RCR_PARITY    (1u << 3)
#define RCR_RATE      (1u << 0)
#define SR_EMPTY      (1u << 0)

static const uint8_t s_rx_sr_op[2]   = { 0x90u, 0xB0u };
static const uint8_t s_rx_fifo_op[2] = { 0xA0u, 0xC0u };

static HAL_StatusTypeDef s_st;
static uint16_t s_glitch;

/* SPI saglik denetimi: her entegrede ACLK registeri yazilan degeri geri vermeli. */
static void spi_check(void);

static void wr8(uint8_t ic, uint8_t op, uint8_t v) { s_st |= HI3593_WriteReg((hi3593_dev_t)ic, op, v); }
static uint8_t rd8(uint8_t ic, uint8_t op)
{
    uint8_t v = 0xEEu;
    s_st |= HI3593_ReadReg((hi3593_dev_t)ic, op, &v);
    return v;
}
static void cmd(uint8_t ic, uint8_t op) { s_st |= HI3593_Command((hi3593_dev_t)ic, op); }

static void tx_word(uint8_t ic, uint32_t w)
{
    uint8_t b[4] = { (uint8_t)(w >> 24), (uint8_t)(w >> 16), (uint8_t)(w >> 8), (uint8_t)w };
    s_st |= HI3593_Write((hi3593_dev_t)ic, OP_W_TX_FIFO, b, 4);
}

static uint32_t rx_word(uint8_t ic, uint8_t rx)
{
    uint8_t b[4] = { 0 };
    s_st |= HI3593_Read((hi3593_dev_t)ic, s_rx_fifo_op[rx], b, 4);
    return ((uint32_t)b[0] << 24) | ((uint32_t)b[1] << 16) | ((uint32_t)b[2] << 8) | b[3];
}

/* Kaynak entegre ve sira numarasina gore kelime.
 * Bit 32..9 (veri, 24 bit): desen ^ kaynaga ozgu deger; tek sirali kelimelerde bit 32 = 1
 *   (parite kapaliyken bit 32 de veri bitidir, o bit de test edilsin).
 * Bit 8..1 (etiket): 0xC0 | kaynak << 4 | sira  -> gelen kelimenin kaynagi etiketten okunur. */
static uint32_t make_word(uint8_t src, uint8_t seq)
{
    static const uint32_t data[A429_EXT_N] = { 0x00A5A5A5u, 0x005A5A5Au, 0x00FF00FFu, 0x0000FF00u };
    uint32_t d = (data[seq % A429_EXT_N] ^ ((uint32_t)src * 0x00111111u)) & 0x007FFFFFu;
    if (seq & 1u) {
        d |= 0x00800000u;
    }
    return (d << 8) | (0xC0u | ((uint32_t)src << 4) | seq);
}

static uint32_t expect_plain(uint8_t src, uint8_t seq)  { return make_word(src, seq); }
static uint32_t expect_parity(uint8_t src, uint8_t seq) { return make_word(src, seq) & 0x7FFFFFFFu; }

/* Tum entegreleri ayni hiz ve ayarlarla hazirlar, FIFO'lari bosaltir. */
static void prep_all(uint8_t rate_bit, uint8_t rcr_extra)
{
    for (uint8_t ic = 0; ic < 3; ic++) {
        wr8(ic, OP_W_ACLK, g_a429_aclk_div);
        wr8(ic, OP_W_TCR, rate_bit ? TCR_RATE : 0u);   /* SELFTEST = 0, TMODE = 0, HIZ = 0 */
        wr8(ic, OP_W_RX1CR, (uint8_t)((rate_bit ? RCR_RATE : 0u) | rcr_extra));
        wr8(ic, OP_W_RX2CR, (uint8_t)((rate_bit ? RCR_RATE : 0u) | rcr_extra));
        cmd(ic, OP_SW_RESET);
    }
}

/* Bir alicinin FIFO'sunu bosaltir; expected_src kaynaginin kelimeleriyle karsilastirir
 * (expected_src < 0 ise hic kelime beklenmez, gelen her kelime "yabanci" sayilir). */
static void drain(uint8_t ic, uint8_t rx, int expected_src, uint8_t n_expected,
                  uint32_t (*expect_fn)(uint8_t, uint8_t), volatile a429_rx_stat_t *st)
{
    st->count = st->match = st->inverted = st->foreign = 0u;
    st->first_bad = 0u;

    for (uint8_t guard = 0; guard < 32u; guard++) {
        uint8_t sr = rd8(ic, s_rx_sr_op[rx]);
        if (sr & 0xC0u) {          /* bit 7-6 her zaman 0 okunur (DS3593 s.6): SPI bozuk */
            s_glitch++;
            break;
        }
        if (sr & SR_EMPTY) {
            break;
        }
        uint32_t w = rx_word(ic, rx);
        uint8_t idx = st->count;
        uint8_t valid = (uint8_t)(expected_src >= 0 && idx < n_expected);
        uint32_t exp = valid ? expect_fn((uint8_t)expected_src, idx) : 0u;

        if (valid && w == exp) {
            st->match++;
        } else if (valid && w == ~exp) {
            st->inverted++;
            if (st->first_bad == 0u) { st->first_bad = w; }
        } else {
            st->foreign++;
            if (st->first_bad == 0u) { st->first_bad = w; }
        }
        st->count++;
    }
}

static void spi_check(void)
{
    for (uint8_t ic = 0; ic < 3; ic++) {
        if (rd8(ic, 0xD4u) != g_a429_aclk_div) {
            s_glitch++;
        }
    }
}

static void wait_words(uint8_t rate_bit, uint32_t n_words)
{
    spi_check();   /* her gonderimden once ve sonra (drain oncesi) SPI denetlenir */
    /* Kelime suresi: yuksek hiz 360 us, dusuk hiz 2880 us (DS3593 s.12); +2 kelime pay */
    uint32_t us = (n_words + 2u) * (rate_bit ? 2880u : 360u);
    HAL_Delay(us / 1000u + 2u);
    spi_check();
}

static uint8_t stat_ok(const volatile a429_rx_stat_t *s)
{
    return (uint8_t)(s->count == A429_EXT_N && s->match == A429_EXT_N);
}

/* Adim 1-2: her verici tek basina gonderir; tum alicilar okunur. O anda yalnizca k
 * konustugu icin her alicida k'nin kelimeleri beklenir (gelmezse alici bagli degildir). */
static void step_single(uint8_t rate_bit, volatile a429_rx_stat_t (*res)[3][2])
{
    for (uint8_t k = 0; k < 3; k++) {
        prep_all(rate_bit, 0u);
        for (uint8_t i = 0; i < A429_EXT_N; i++) {
            tx_word(k, make_word(k, i));
        }
        cmd(k, OP_TX_SEND);
        wait_words(rate_bit, A429_EXT_N);

        for (uint8_t ic = 0; ic < 3; ic++) {
            for (uint8_t rx = 0; rx < 2; rx++) {
                drain(ic, rx, (int)k, A429_EXT_N, expect_plain, &res[k][ic][rx]);
            }
        }
    }
}

/* Yuksek VEYA dusuk hizda kelime goren alici, o vericiye bagli sayilir
 * (bir baglanti yalnizca bir hizda calisiyor olabilir; bu da bir bulgudur). */
static void discover(volatile a429_ext_result_t *r)
{
    r->n_links = 0u;
    for (uint8_t k = 0; k < 3; k++) {
        r->tx_targets[k] = 0u;
    }
    for (uint8_t ic = 0; ic < 3; ic++) {
        for (uint8_t rx = 0; rx < 2; rx++) {
            uint8_t src = A429_EXT_NONE;
            for (uint8_t k = 0; k < 3; k++) {
                if (r->hs[k][ic][rx].count != 0u || r->ls[k][ic][rx].count != 0u) {
                    src = (src == A429_EXT_NONE) ? k : A429_EXT_MULTI;
                }
            }
            r->rx_src[ic][rx] = src;
            if (src < 3u) {
                r->tx_targets[src]++;
                r->n_links++;
            }
        }
    }
}

/* Adim 3: tum vericiler ayni anda; her alici yalnizca kendi kaynagini almali. */
static void step_concurrent(volatile a429_ext_result_t *r)
{
    prep_all(0u, 0u);
    for (uint8_t k = 0; k < 3; k++) {
        for (uint8_t i = 0; i < A429_EXT_N; i++) {
            tx_word(k, make_word(k, i));
        }
    }
    for (uint8_t k = 0; k < 3; k++) {
        cmd(k, OP_TX_SEND);
    }
    wait_words(0u, A429_EXT_N);
    for (uint8_t ic = 0; ic < 3; ic++) {
        for (uint8_t rx = 0; rx < 2; rx++) {
            uint8_t src = r->rx_src[ic][rx];
            drain(ic, rx, (src < 3u) ? (int)src : -1, A429_EXT_N, expect_plain, &r->concurrent[ic][rx]);
        }
    }
}

/* Adim 4: parite. Verici tek parite ekler; alicilar kontrol eder ve dogruysa bit32'ye 0 yazar. */
static void step_parity(volatile a429_ext_result_t *r, uint8_t rate_bit, volatile uint8_t *result)
{
    for (uint8_t k = 0; k < 3; k++) {
        if (r->tx_targets[k] == 0u) {
            continue;
        }
        prep_all(rate_bit, RCR_PARITY);
        wr8(k, OP_W_TCR, (uint8_t)(TCR_TPARITY | (rate_bit ? TCR_RATE : 0u)));
        for (uint8_t i = 0; i < A429_EXT_N; i++) {
            tx_word(k, make_word(k, i));
        }
        cmd(k, OP_TX_SEND);
        wait_words(rate_bit, A429_EXT_N);

        uint8_t ok = 1u;
        for (uint8_t ic = 0; ic < 3; ic++) {
            for (uint8_t rx = 0; rx < 2; rx++) {
                if (r->rx_src[ic][rx] == k) {
                    a429_rx_stat_t st;
                    drain(ic, rx, (int)k, A429_EXT_N, expect_parity, (volatile a429_rx_stat_t *)&st);
                    if (st.match != A429_EXT_N || st.count != A429_EXT_N) {
                        ok = 0u;
                    }
                }
            }
        }
        result[k] = ok;
    }
}

/* Adim 5: HIZ. Surucu cikislari yuksek empedansta iken hicbir aliciya kelime gitmemeli.
 * Dusuk hizda yapilir: yalnizca dusuk hizda calisan bir baglantida da anlamli olsun. */
static void step_hiz(volatile a429_ext_result_t *r)
{
    for (uint8_t k = 0; k < 3; k++) {
        if (r->tx_targets[k] == 0u) {
            continue;
        }
        uint32_t total = 0u;
        prep_all(1u, 0u);
        wr8(k, OP_W_TCR, TCR_HIZ | TCR_RATE);
        for (uint8_t i = 0; i < 2u; i++) {
            tx_word(k, make_word(k, i));
        }
        cmd(k, OP_TX_SEND);
        wait_words(1u, 2u);
        for (uint8_t ic = 0; ic < 3; ic++) {
            for (uint8_t rx = 0; rx < 2; rx++) {
                a429_rx_stat_t st;
                drain(ic, rx, -1, 0, expect_plain, (volatile a429_rx_stat_t *)&st);
                total += st.count;
            }
        }
        wr8(k, OP_W_TCR, 0u);
        r->hiz_leak[k] = (uint8_t)(total > 255u ? 255u : total);
        r->hiz_blocked[k] = (uint8_t)(total == 0u);
    }
}

void A429_Ext_Run(void)
{
    volatile a429_ext_result_t *r = &g_a429_ext;

    for (uint32_t i = 0; i < sizeof(*r); i++) {
        ((volatile uint8_t *)r)[i] = 0u;
    }
    s_st = HAL_OK;
    s_glitch = 0u;
    r->aclk_div = g_a429_aclk_div;

    HI3593_HardwareReset();

    step_single(0u, r->hs);
    step_single(1u, r->ls);
    discover(r);
    step_concurrent(r);
    step_parity(r, 0u, r->parity_hs_ok);
    step_parity(r, 1u, r->parity_ls_ok);
    step_hiz(r);

    /* Varsayilan duruma don: tum entegreler normal mod, FIFO'lar bos */
    prep_all(0u, 0u);

    /* --- Ozet: yalnizca bulunan baglantilar degerlendirilir --- */
    uint8_t ok = (uint8_t)(r->n_links > 0u);
    if (g_a429_ext_expected_links != 0u && r->n_links < g_a429_ext_expected_links) {
        ok = 0u;   /* beklenen bir baglantidan hic kelime gelmedi */
    }

    for (uint8_t ic = 0; ic < 3; ic++) {
        for (uint8_t rx = 0; rx < 2; rx++) {
            uint8_t src = r->rx_src[ic][rx];
            if (src == A429_EXT_MULTI) {
                ok = 0u;                       /* ayni aliciya iki verici: kablolama hatasi */
            }
            r->rx_pass[ic][rx] = (uint8_t)(src < 3u &&
                                           stat_ok(&r->hs[src][ic][rx]) &&
                                           stat_ok(&r->ls[src][ic][rx]) &&
                                           stat_ok(&r->concurrent[ic][rx]));
            if (src < 3u && !r->rx_pass[ic][rx]) {
                ok = 0u;
            }
        }
    }

    for (uint8_t k = 0; k < 3; k++) {
        if (r->tx_targets[k] == 0u) {
            r->tx_pass[k] = 0u;
            continue;
        }
        uint8_t all_rx = 1u;
        for (uint8_t ic = 0; ic < 3; ic++) {
            for (uint8_t rx = 0; rx < 2; rx++) {
                if (r->rx_src[ic][rx] == k && !r->rx_pass[ic][rx]) {
                    all_rx = 0u;
                }
            }
        }
        r->tx_pass[k] = (uint8_t)(all_rx && r->parity_hs_ok[k] && r->parity_ls_ok[k] && r->hiz_blocked[k]);
        if (!r->tx_pass[k]) {
            ok = 0u;
        }
    }

    r->spi_error = (uint8_t)(s_st != HAL_OK);
    r->spi_glitches = s_glitch;
    r->all_pass = (uint8_t)(ok && !r->spi_error && s_glitch == 0u);
    r->done = 1u;
}

/* ---------- Kesintisiz gonderim ---------- */

#define TCR_TMODE (1u << 5)
#define TSR_TFHALF (1u << 1)

void A429_Flood_Poll(void)
{
    static uint8_t active = 0u;      /* su an gonderen entegre (1..3), 0 = yok */
    static uint8_t active_ls = 0u;
    static uint8_t seq = 0u;
    uint8_t want = g_a429_flood_ic;
    uint8_t want_ls = g_a429_flood_lowspeed ? 1u : 0u;

    if (want > 3u) {
        want = 0u;
    }

    /* Durdur veya entegre/hiz degisti: eskiyi normal moda al */
    if (active != 0u && (want != active || want_ls != active_ls)) {
        uint8_t ic = (uint8_t)(active - 1u);
        wr8(ic, OP_W_TCR, 0u);
        cmd(ic, OP_SW_RESET);
        active = 0u;
    }

    /* Baslat: TMODE = 1 -> FIFO'ya yazilan kelime hemen gonderilir */
    if (active == 0u && want != 0u) {
        uint8_t ic = (uint8_t)(want - 1u);
        wr8(ic, OP_W_ACLK, g_a429_aclk_div);
        cmd(ic, OP_SW_RESET);
        wr8(ic, OP_W_TCR, (uint8_t)(TCR_TMODE | (want_ls ? TCR_RATE : 0u)));
        active = want;
        active_ls = want_ls;
        g_a429_flood_words = 0u;
    }

    /* FIFO yari doluluktan azsa doldur (16 kelimeye kadar) */
    if (active != 0u) {
        uint8_t ic = (uint8_t)(active - 1u);
        if ((rd8(ic, 0x80u) & TSR_TFHALF) == 0u) {
            for (uint8_t i = 0; i < 8u; i++) {
                tx_word(ic, make_word(ic, (uint8_t)(seq++ % A429_EXT_N)));
                g_a429_flood_words++;
            }
        }
    }
}
