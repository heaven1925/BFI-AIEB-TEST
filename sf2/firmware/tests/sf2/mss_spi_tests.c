#include "sf2/mss_spi_tests.h"
#include "CMSIS/m2sxxx.h"
#include "io/io_time.h"

#define SYSREG_LOOPBACK_SPI   (1u << 1)   /* MSS SPI_0 <-> SPI_1 */

/* MSS SPI yazmac bitleri (mss_spi.c icinde tanimli, baslikta yok) */
#define SPI_CMD_TX_FIFO_RESET (1u << 3)
#define SPI_CMD_RX_FIFO_RESET (1u << 2)
#define SPI_STAT_RX_EMPTY     (1u << 6)

#define LB_FRAMES   16u    /* bagimli FIFO'ya onceden yuklenen cerceve (FIFO 32) */
#define LB_BURSTS   4u     /* her ayarda tekrar */

static const mss_spi_protocol_mode_t s_modes[] = {
    MSS_SPI_MODE0, MSS_SPI_MODE1, MSS_SPI_MODE2, MSS_SPI_MODE3
};
/* 100 MHz APB'de 6.25 MHz, 1.56 MHz (AIEB'nin kullandigi), 390 kHz */
static const uint32_t s_divs[] = { 16u, 64u, 256u };

/* Basit LCG: tekrarlanabilir, her cagrida farkli desen */
static uint8_t next_byte(uint32_t *seed)
{
    *seed = *seed * 1664525u + 1013904223u;
    return (uint8_t)(*seed >> 24);
}

static void fill(uint8_t *buf, uint32_t n, uint32_t seed, uint32_t burst)
{
    /* Ilk burst sabit uc desenler, digerleri sahte rastgele */
    static const uint8_t fixed[LB_FRAMES] = {
        0x00, 0xFF, 0x55, 0xAA, 0x01, 0x80, 0x7F, 0xFE,
        0x0F, 0xF0, 0x33, 0xCC, 0x3C, 0xC3, 0x5A, 0xA5
    };
    for (uint32_t i = 0; i < n; i++) {
        buf[i] = (burst == 0u) ? fixed[i] : next_byte(&seed);
    }
}

typedef struct {
    uint32_t m_bad;      /* ana tarafinda yanlis alinan */
    uint32_t s_bad;      /* bagimli tarafinda yanlis alinan */
    uint32_t s_missing;  /* bagimliya hic ulasmayan */
    uint8_t m_first_exp, m_first_got;
    uint8_t s_first_exp, s_first_got;
} lb_stats_t;

static void run_burst(const mss_spi_lb_fixture_t *f, mss_spi_protocol_mode_t mode,
                      uint32_t div, const uint8_t *m_tx, const uint8_t *s_tx, lb_stats_t *st)
{
    uint8_t m_rx[LB_FRAMES];
    uint8_t s_rx[LB_FRAMES + 4u];
    uint32_t s_n = 0u;
    SPI_TypeDef *sr;

    /* Bagimli: kesmesiz, FIFO'lar dogrudan yazmactan surulur (cerceveleri onceden yukler). */
    MSS_SPI_init(f->slave);
    MSS_SPI_configure_slave_mode(f->slave, mode, 8u);
    NVIC_DisableIRQ(f->slave->irqn);
    sr = f->slave->hw_reg;
    sr->COMMAND |= SPI_CMD_TX_FIFO_RESET | SPI_CMD_RX_FIFO_RESET;
    for (uint32_t i = 0; i < LB_FRAMES; i++) {
        sr->TX_DATA = s_tx[i];
    }

    /* Ana */
    MSS_SPI_init(f->master);
    MSS_SPI_configure_master_mode(f->master, MSS_SPI_SLAVE_0, mode, div, 8u);
    MSS_SPI_set_slave_select(f->master, MSS_SPI_SLAVE_0);
    for (uint32_t i = 0; i < LB_FRAMES; i++) {
        m_rx[i] = (uint8_t)MSS_SPI_transfer_frame(f->master, m_tx[i]);
    }
    MSS_SPI_clear_slave_select(f->master, MSS_SPI_SLAVE_0);

    /* Bagimlinin aldiklari */
    uint32_t t0 = io_time_us();
    while (s_n < sizeof(s_rx) && (uint32_t)(io_time_us() - t0) < 1000u) {
        if ((sr->STATUS & SPI_STAT_RX_EMPTY) == 0u) {
            s_rx[s_n++] = (uint8_t)sr->RX_DATA;
        }
    }

    for (uint32_t i = 0; i < LB_FRAMES; i++) {
        if (m_rx[i] != s_tx[i]) {
            if (st->m_bad == 0u) {
                st->m_first_exp = s_tx[i];
                st->m_first_got = m_rx[i];
            }
            st->m_bad++;
        }
        if (i >= s_n) {
            st->s_missing++;
        } else if (s_rx[i] != m_tx[i]) {
            if (st->s_bad == 0u) {
                st->s_first_exp = m_tx[i];
                st->s_first_got = s_rx[i];
            }
            st->s_bad++;
        }
    }
}

void mss_spi_test_internal_loopback(tk_ctx_t *t, void *arg)
{
    const mss_spi_lb_fixture_t *f = (const mss_spi_lb_fixture_t *)arg;
    uint32_t seed = 0x1234567u;
    uint32_t total = 0u;

    SYSREG->LOOPBACK_CR |= SYSREG_LOOPBACK_SPI;

    for (uint32_t m = 0; m < sizeof(s_modes) / sizeof(s_modes[0]); m++) {
        for (uint32_t d = 0; d < sizeof(s_divs) / sizeof(s_divs[0]); d++) {
            lb_stats_t st = { 0u, 0u, 0u, 0u, 0u, 0u, 0u };
            uint8_t m_tx[LB_FRAMES];
            uint8_t s_tx[LB_FRAMES];

            for (uint32_t b = 0; b < LB_BURSTS; b++) {
                fill(m_tx, LB_FRAMES, seed, b);
                seed = seed * 31u + 7u;
                fill(s_tx, LB_FRAMES, seed, b);
                if (b == 0u) {
                    /* bagimli ters desen gondersin: iki yon karismasin */
                    for (uint32_t i = 0; i < LB_FRAMES; i++) {
                        s_tx[i] = (uint8_t)~m_tx[i];
                    }
                }
                seed = seed * 31u + 7u;
                run_burst(f, s_modes[m], s_divs[d], m_tx, s_tx, &st);
                total += LB_FRAMES;
            }

            uint32_t frames = LB_FRAMES * LB_BURSTS;
            if (st.m_bad == 0u && st.s_bad == 0u && st.s_missing == 0u) {
                tk_info(t, "mod %u, bolen %3u: %u cerceve iki yonde dogru",
                        m, s_divs[d], frames);
            } else {
                tk_check(t, st.m_bad == 0u,
                         "mod %u, bolen %u: ana %u/%u yanlis aldi (ilk: beklenen %02X gelen %02X)",
                         m, s_divs[d], st.m_bad, frames, st.m_first_exp, st.m_first_got);
                tk_check(t, st.s_bad == 0u && st.s_missing == 0u,
                         "mod %u, bolen %u: bagimli %u yanlis, %u eksik (ilk: beklenen %02X gelen %02X)",
                         m, s_divs[d], st.s_bad, st.s_missing, st.s_first_exp, st.s_first_got);
            }
        }
    }

    /* Temizlik: loopback kapali, bagimli birim resette, ana birim asil ayarlarinda. */
    SYSREG->LOOPBACK_CR &= ~SYSREG_LOOPBACK_SPI;
    NVIC_DisableIRQ(f->slave->irqn);
    SYSREG->SOFT_RST_CR |= (f->slave == &g_mss_spi0) ? SYSREG_SPI0_SOFTRESET_MASK
                                                     : SYSREG_SPI1_SOFTRESET_MASK;
    if (f->restore != NULL) {
        f->restore();
    }
    tk_info(t, "toplam %u cerceve x 2 yon", total);
}
