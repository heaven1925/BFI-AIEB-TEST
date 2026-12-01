/**
 * @file a429ip.c
 * @brief ARINC 429 IP core driver. Register sequences are identical to the validated baseline.
 * @requirement AIEB-LLR-0040
 */
#include "a429ip/a429ip.h"
#include "aieb_a429_word.h"
#include "aieb_reg.h"

/* Register word index of a byte offset */
#define W(off)        ((off) / 4u)
#define R_ID          W(A429IP_REG_ID)
#define R_CTRL        W(A429IP_REG_CTRL)
#define R_IRQSTAT     W(A429IP_REG_IRQSTAT)
#define R_IRQEN       W(A429IP_REG_IRQEN)
#define R_SCRATCH     W(A429IP_REG_SCRATCH)
#define R_CFG         W(A429IP_REG_CFG)

#define TX_BASE(ch)   W(A429IP_TX_BASE + (ch) * A429IP_TX_STRIDE)
#define RX_BASE(ch)   W(A429IP_RX_BASE + (ch) * A429IP_RX_STRIDE)
#define TX_CTRL       W(A429IP_TX_CTRL)
#define TX_STAT       W(A429IP_TX_STAT)
#define TX_DATA       W(A429IP_TX_DATA)
#define TX_GAP        W(A429IP_TX_GAP)
#define RX_CTRL       W(A429IP_RX_CTRL)
#define RX_STAT       W(A429IP_RX_STAT)
#define RX_DATA       W(A429IP_RX_DATA)
#define RX_LBL0       W(A429IP_RX_LBL0)

static inline uint32_t rd(const a429ip_t *d, uint32_t r) { return AIEB_REG_READ32(&d->regs[r]); }
static inline void wr(const a429ip_t *d, uint32_t r, uint32_t v) { AIEB_REG_WRITE32(&d->regs[r], v); }

static uint32_t cfg_field(const a429ip_t *d, uint32_t mask, uint32_t shift)
{
    return (rd(d, R_CFG) & mask) >> shift;
}

void a429ip_init(a429ip_t *d, uintptr_t base)
{
    d->regs = (volatile uint32_t *)base;
}

uint32_t a429ip_id(const a429ip_t *d)            { return rd(d, R_ID); }
bool a429ip_probe(const a429ip_t *d)             { return rd(d, R_ID) == A429IP_ID_VALUE; }
uint32_t a429ip_num_tx(const a429ip_t *d)        { return cfg_field(d, A429IP_CFG_NUM_TX_MASK, A429IP_CFG_NUM_TX_SHIFT); }
uint32_t a429ip_num_rx(const a429ip_t *d)        { return cfg_field(d, A429IP_CFG_NUM_RX_MASK, A429IP_CFG_NUM_RX_SHIFT); }
uint32_t a429ip_tx_fifo_depth(const a429ip_t *d) { return 1u << cfg_field(d, A429IP_CFG_TX_AW_MASK, A429IP_CFG_TX_AW_SHIFT); }
uint32_t a429ip_rx_fifo_depth(const a429ip_t *d) { return 1u << cfg_field(d, A429IP_CFG_RX_AW_MASK, A429IP_CFG_RX_AW_SHIFT); }
void a429ip_scratch_write(const a429ip_t *d, uint32_t v) { wr(d, R_SCRATCH, v); }
uint32_t a429ip_scratch_read(const a429ip_t *d)  { return rd(d, R_SCRATCH); }

/* @requirement AIEB-LLR-0041 */
void a429ip_reset(const a429ip_t *d)
{
    static const uint32_t open_filter[A429IP_RX_LBL_COUNT] = {
        0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu,
        0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu
    };

    wr(d, R_IRQEN, 0u);
    wr(d, R_CTRL, 0u);
    for (uint32_t ch = 0u; ch < A429IP_MAX_CH; ch++) {
        if (ch < a429ip_num_tx(d)) {
            a429ip_tx_disable(d, ch);
            wr(d, TX_BASE(ch) + TX_GAP, A429IP_GAP_MIN);
        }
        if (ch < a429ip_num_rx(d)) {
            a429ip_rx_disable(d, ch);
            a429ip_rx_set_label_filter(d, ch, open_filter, false);
        }
    }
}

/* @requirement AIEB-LLR-0046 */
void a429ip_set_loopback(const a429ip_t *d, bool on)
{
    wr(d, R_CTRL, on ? A429IP_CTRL_LOOPBACK : 0u);
}

bool a429ip_loopback(const a429ip_t *d)
{
    return (rd(d, R_CTRL) & A429IP_CTRL_LOOPBACK) != 0u;
}

/* ------------------------------------------------------------------ TX */
/* @requirement AIEB-LLR-0042 */
void a429ip_tx_enable(const a429ip_t *d, uint32_t ch, const a429ip_tx_config_t *cfg)
{
    uint32_t c = A429IP_TX_CTRL_EN | (cfg->high_speed ? A429IP_TX_CTRL_HS : 0u) |
                 (cfg->parity_gen ? A429IP_TX_CTRL_PAR : 0u);

    wr(d, TX_BASE(ch) + TX_GAP, (cfg->gap_bits < A429IP_GAP_MIN) ? A429IP_GAP_MIN : cfg->gap_bits);
    wr(d, TX_BASE(ch) + TX_CTRL, c | A429IP_TX_CTRL_CLR);
    wr(d, TX_BASE(ch) + TX_STAT, A429IP_TXS_OVF);
}

/* @requirement AIEB-LLR-0042 */
void a429ip_tx_disable(const a429ip_t *d, uint32_t ch)
{
    wr(d, TX_BASE(ch) + TX_CTRL, A429IP_TX_CTRL_CLR);
    wr(d, TX_BASE(ch) + TX_STAT, A429IP_TXS_OVF);
}

/* @requirement AIEB-LLR-0043 */
bool a429ip_tx_write(const a429ip_t *d, uint32_t ch, uint32_t word)
{
    if ((rd(d, TX_BASE(ch) + TX_STAT) & A429IP_TXS_FULL) != 0u) {
        return false;
    }
    wr(d, TX_BASE(ch) + TX_DATA, word);
    return true;
}

uint32_t a429ip_tx_status(const a429ip_t *d, uint32_t ch)
{
    return rd(d, TX_BASE(ch) + TX_STAT);
}

bool a429ip_tx_idle(const a429ip_t *d, uint32_t ch)
{
    uint32_t s = rd(d, TX_BASE(ch) + TX_STAT);
    return (s & A429IP_TXS_EMPTY) != 0u && (s & A429IP_TXS_BUSY) == 0u;
}

/* ------------------------------------------------------------------ RX */
/* @requirement AIEB-LLR-0044 */
void a429ip_rx_enable(const a429ip_t *d, uint32_t ch, const a429ip_rx_config_t *cfg)
{
    uint32_t keep = rd(d, RX_BASE(ch) + RX_CTRL) & A429IP_RX_CTRL_LFLT;   /* filter setting stays */
    uint32_t c = A429IP_RX_CTRL_EN | (cfg->high_speed ? A429IP_RX_CTRL_HS : 0u) |
                 (cfg->parity_check ? A429IP_RX_CTRL_PAR : 0u);

    wr(d, RX_BASE(ch) + RX_CTRL, c | keep | A429IP_RX_CTRL_CLR);
    a429ip_rx_clear_errors(d, ch, A429IP_RXS_ERRORS);
}

/* @requirement AIEB-LLR-0044 */
void a429ip_rx_disable(const a429ip_t *d, uint32_t ch)
{
    uint32_t keep = rd(d, RX_BASE(ch) + RX_CTRL) & A429IP_RX_CTRL_LFLT;

    wr(d, RX_BASE(ch) + RX_CTRL, keep | A429IP_RX_CTRL_CLR);
    a429ip_rx_clear_errors(d, ch, A429IP_RXS_ERRORS);
}

uint32_t a429ip_rx_status(const a429ip_t *d, uint32_t ch)
{
    return rd(d, RX_BASE(ch) + RX_STAT);
}

/* @requirement AIEB-LLR-0044 */
bool a429ip_rx_read(const a429ip_t *d, uint32_t ch, uint32_t *word)
{
    if ((rd(d, RX_BASE(ch) + RX_STAT) & A429IP_RXS_EMPTY) != 0u) {
        return false;
    }
    *word = rd(d, RX_BASE(ch) + RX_DATA);
    return true;
}

/* @requirement AIEB-LLR-0044 */
void a429ip_rx_clear_errors(const a429ip_t *d, uint32_t ch, uint32_t mask)
{
    wr(d, RX_BASE(ch) + RX_STAT, mask & A429IP_RXS_ERRORS);
}

/* @requirement AIEB-LLR-0045 */
void a429ip_rx_set_label_filter(const a429ip_t *d, uint32_t ch, const uint32_t allow[8], bool on)
{
    uint32_t c = rd(d, RX_BASE(ch) + RX_CTRL) &
                 (A429IP_RX_CTRL_EN | A429IP_RX_CTRL_HS | A429IP_RX_CTRL_PAR);

    for (uint32_t k = 0u; k < A429IP_RX_LBL_COUNT; k++) {
        wr(d, RX_BASE(ch) + RX_LBL0 + k, allow[k]);
    }
    wr(d, RX_BASE(ch) + RX_CTRL, c | (on ? A429IP_RX_CTRL_LFLT : 0u));
}

void a429ip_label_filter_clear(uint32_t allow[8])
{
    for (uint32_t k = 0u; k < A429IP_RX_LBL_COUNT; k++) {
        allow[k] = 0u;
    }
}

/* @requirement AIEB-LLR-0045 */
void a429ip_label_filter_add(uint32_t allow[8], uint8_t label_octal)
{
    uint8_t raw = a429_reverse8(label_octal);      /* the filter is indexed by the wire-order byte */
    allow[raw >> 5] |= 1u << (raw & 31u);
}

/* ------------------------------------------------------------------ interrupt */
/* @requirement AIEB-LLR-0046 */
void a429ip_irq_enable(const a429ip_t *d, uint32_t mask)
{
    wr(d, R_IRQEN, mask);
}

/* @requirement AIEB-LLR-0046 */
uint32_t a429ip_irq_status(const a429ip_t *d)
{
    return rd(d, R_IRQSTAT);
}
